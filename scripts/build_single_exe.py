import ctypes
import os
import shutil
import struct
import subprocess
import sys
import zlib
from ctypes import wintypes
from pathlib import Path

PVOID = ctypes.c_void_p
SIZE_T = ctypes.c_size_t


def find_msbuild() -> Path:
    """Find MSBuild from PATH or the latest Visual Studio installation."""
    on_path = shutil.which("msbuild.exe") or shutil.which("msbuild")
    if on_path:
        return Path(on_path)

    vswhere = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / (
        "Microsoft Visual Studio/Installer/vswhere.exe"
    )
    if vswhere.exists():
        result = subprocess.run(
            [str(vswhere), "-latest", "-products", "*", "-requires",
             "Microsoft.Component.MSBuild", "-find", r"MSBuild\**\Bin\MSBuild.exe"],
            capture_output=True,
            text=True,
            check=False,
        )
        candidates = [Path(line.strip()) for line in result.stdout.splitlines() if line.strip()]
        if candidates:
            return candidates[0]

    raise FileNotFoundError(
        "MSBuild was not found. Install Visual Studio with the C++ desktop workload."
    )


def compress_buffer(compressor, data: bytes) -> bytes:
    required = SIZE_T()
    cabinet.Compress(compressor, data, len(data), None, 0, ctypes.byref(required))
    if required.value == 0:
        raise RuntimeError("Could not determine compressed payload size")
    output = (ctypes.c_char * required.value)()
    written = SIZE_T()
    if not cabinet.Compress(
        compressor, data, len(data), output, required.value, ctypes.byref(written)
    ):
        raise RuntimeError("Payload compression failed")
    return bytes(output[: written.value])


def build_package(source_dir: Path, output_bin: Path) -> int:
    cabinet.CreateCompressor.argtypes = [wintypes.DWORD, PVOID, ctypes.POINTER(PVOID)]
    cabinet.CreateCompressor.restype = wintypes.BOOL
    cabinet.Compress.argtypes = [PVOID, ctypes.c_char_p, SIZE_T, PVOID, SIZE_T, ctypes.POINTER(SIZE_T)]
    cabinet.Compress.restype = wintypes.BOOL
    cabinet.CloseCompressor.argtypes = [PVOID]

    files = []
    for path in source_dir.rglob("*"):
        if not path.is_file():
            continue
        if path.suffix.lower() in {".pdb", ".tlog", ".lastbuildstate", ".iobj", ".ipdb", ".ilk", ".obj"}:
            continue
        if "embed" in str(path.relative_to(source_dir)).lower():
            continue
        files.append((path.relative_to(source_dir).as_posix(), path))
    files.sort(key=lambda item: item[0])
    if not files:
        raise RuntimeError(f"No Release files found in {source_dir}")

    compressor = PVOID()
    if not cabinet.CreateCompressor(2, None, ctypes.byref(compressor)):
        raise RuntimeError("Could not create Windows MSZIP compressor")

    packed = bytearray()
    hash_bytes = bytearray()
    total = 0
    try:
        for relative_path, full_path in files:
            data = full_path.read_bytes()
            path_bytes = relative_path.encode("utf-8")
            if len(path_bytes) > 0xFFFF:
                raise RuntimeError(f"Payload path is too long: {relative_path}")
            compressed = compress_buffer(compressor, data)
            packed.extend(struct.pack("<H", len(path_bytes)))
            packed.extend(path_bytes)
            packed.extend(struct.pack("<II", len(data), len(compressed)))
            packed.extend(compressed)
            hash_bytes.extend(data)
            total += len(data)
    finally:
        cabinet.CloseCompressor(compressor)

    version = zlib.crc32(hash_bytes) & 0xFFFFFFFF
    output_bin.write_bytes(struct.pack("<8sIII", b"GBDPIPK1", 2, version, len(files)) + packed)
    print(
        f"Packed {len(files)} files; {total / 1024 / 1024:.2f} MiB source, "
        f"{len(packed) / 1024 / 1024:.2f} MiB compressed."
    )
    return version


def verify_no_profile_paths(executable: Path) -> None:
    data = executable.read_bytes().lower()
    profile = os.environ.get("USERPROFILE", "")
    username = os.environ.get("USERNAME", "")
    candidates = [profile, profile.replace("\\", "/"), username]
    leaks = sorted(
        {
            value
            for value in candidates
            if value
            and (
                value.lower().encode("utf-8") in data
                or value.lower().encode("utf-16le") in data
            )
        }
    )
    if leaks:
        raise RuntimeError("Machine-specific profile path or username found in EXE: " + ", ".join(leaks))


def main() -> int:
    root = Path(__file__).resolve().parents[1]
    source_dir = root / "GoodByDpi_App" / "GoodByDpi_App" / "x64" / "Release"
    payload = root / "GoodByDpi_Launcher" / "payload.bin"
    launcher_project = root / "GoodByDpi_Launcher" / "GoodByDpi_Launcher.vcxproj"
    final_exe = root / "GoodByDpi.exe"

    if not source_dir.is_dir():
        print(f"Release output not found: {source_dir}. Build the app first.", file=sys.stderr)
        return 1

    try:
        print("Building embedded payload...")
        build_package(source_dir, payload)
        msbuild = find_msbuild()
        print(f"Building standalone launcher with {msbuild}...")
        subprocess.run(
            [str(msbuild), str(launcher_project), "/p:Configuration=Release", "/p:Platform=x64", "/t:Rebuild", "/m"],
            check=True,
        )
        built_exe = root / "GoodByDpi_Launcher" / "x64" / "Release" / "GoodByDpi_Launcher.exe"
        if not built_exe.is_file():
            raise FileNotFoundError(f"Launcher output not found: {built_exe}")
        verify_no_profile_paths(built_exe)
        shutil.copy2(built_exe, final_exe)
        payload.unlink(missing_ok=True)
        print(f"Created standalone executable: {final_exe} ({final_exe.stat().st_size / 1024 / 1024:.2f} MiB)")
        print("Verified: current user profile and username are absent from the EXE.")
    except (OSError, RuntimeError, subprocess.CalledProcessError) as exc:
        print(f"Packaging failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    if os.name != "nt":
        raise SystemExit("This packager requires Windows.")
    cabinet = ctypes.WinDLL("Cabinet.dll")
    raise SystemExit(main())
