"""Build a background-app VPK from the two VitaSDK executable outputs."""

import argparse
import os
from pathlib import Path
import struct
import subprocess
import zipfile
from tempfile import TemporaryDirectory
from shutil import copytree

TITLE = "DSDSZT003"
SERVICE = "DSDSZT004"


def boot_param(path, output, background):
    data = bytearray(path.read_bytes())
    # FSELF control record 6 holds the 256-byte application boot parameters.
    header_size = struct.unpack_from("<Q", data, 16)[0]
    signature = struct.pack("<IIQ", 6, 0x110, 1)
    off = data.find(signature, 0x100, header_size)
    if off < 0 or data.find(signature, off + 1, header_size) >= 0:
        raise ValueError(f"unexpected SELF boot parameter layout in {path}")
    param = off + len(signature)
    expected = (1, 3, 0, 0x4000) if background else (1, 0, 0, 0x2000)
    if struct.unpack_from("<4I", data, param) != expected:
        raise ValueError(f"unexpected executable budget in {path}")
    if background:
        # Match the background-service boot parameters of GrapheneCt's BGFTP.
        struct.pack_into("<I", data, param + 20, 0x12)
    output.write_bytes(data)


def content_id(title):
    return f"HB0000-{title}_00-ZEROVITA00000000"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("package", type=Path)
    args = parser.parse_args()
    sdk = Path(os.environ["VITASDK"]) / "bin"
    with TemporaryDirectory(dir=args.package.parent) as tmp:
        pack(args.build, Path(tmp), args.package, sdk)


def pack(build, stage, package, sdk):
    sys = stage / "sce_sys"
    project = Path(__file__).resolve().parent.parent
    copytree(project / "assets" / "sce_sys", sys)
    copytree(project / "licenses", stage / "licenses")
    (stage / "licenses" / "ZeroVita.txt").write_bytes((project / "LICENSE").read_bytes())
    boot_param(build / "eboot.bin", stage / "eboot.bin", False)
    boot_param(build / "eboot2.bin", stage / "eboot2.bin", True)
    subprocess.run([
        str(sdk / "vita-mksfoex"), "-s", f"TITLE_ID={TITLE}", "-s", "CATEGORY=gdc",
        "-d", "ATTRIBUTE=16814080", "-d", "ATTRIBUTE_MINOR=17",
        "-d", "PSP2_SYSTEM_VER=56623104", "-s", f"CONTENT_ID={content_id(TITLE)}",
        "-s", "APP_VER=01.02", "ZeroVita", str(sys / "param.sfo"),
    ], check=True)
    subprocess.run([
        str(sdk / "vita-mksfoex"), "-s", f"TITLE_ID={SERVICE}", "-s", "CATEGORY=gdd",
        "-d", "ATTRIBUTE=528384", "-s", f"CONTENT_ID={content_id(SERVICE)}",
        "-s", f"INSTALL_DIR_ADDCONT={TITLE}", "-s", f"INSTALL_DIR_SAVEDATA={TITLE}",
        "ZeroVita Service", str(sys / "param2.sfo"),
    ], check=True)
    with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(stage.rglob("*")):
            if path.is_file():
                archive.write(path, path.relative_to(stage))


if __name__ == "__main__":
    main()
