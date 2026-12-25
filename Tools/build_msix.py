#!/usr/bin/env python3
"""
Hazaribagh Galiz — Microsoft Store MSIX Package Builder
Prepares Store/AppxContent/ with AppxManifest.xml, Store icon assets generated from
logo-mark.svg & T_Splash_Hazaribagh.png, stages the packaged Shipping build from
Build/Windows/, and runs Windows SDK makeappx.exe to produce Store/HazaribaghGaliz_1.1.3.0_x64.msix.
"""

import os
import shutil
import subprocess
import sys

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
BUILD_WIN = os.path.join(ROOT_DIR, "Build", "Win64_v2_1_characters")
# UAT may archive into a "Windows" subfolder; pack its contents so the exe stays at the package root as before.
if os.path.exists(os.path.join(BUILD_WIN, "Windows", "HazaribaghGaliz.exe")):
    BUILD_WIN = os.path.join(BUILD_WIN, "Windows")
STORE_DIR = os.path.join(ROOT_DIR, "Store")
APPX_STAGE = os.path.join(STORE_DIR, "AppxContent")
ASSETS_DIR = os.path.join(APPX_STAGE, "Assets")
LOGO_PNG = os.path.join(ROOT_DIR, "Data", "T_KP_LogoMark.png")
SPLASH_PNG = os.path.join(ROOT_DIR, "Data", "T_Splash_Hazaribagh.png")
OUT_MSIX = os.path.join(STORE_DIR, "HazaribaghGaliz_2.1.0.0_x64.msix")
MAKEAPPX = r"C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\makeappx.exe"


def resize_png_dotnet(src: str, dst: str, w: int, h: int):
    ps = f"""
Add-Type -AssemblyName System.Drawing
$img = [System.Drawing.Image]::FromFile('{src}')
$bmp = New-Object System.Drawing.Bitmap({w}, {h})
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$g.Clear([System.Drawing.Color]::FromArgb(255, 13, 19, 31))
$g.DrawImage($img, 0, 0, {w}, {h})
$bmp.Save('{dst}', [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose()
$bmp.Dispose()
$img.Dispose()
"""
    subprocess.run(["powershell", "-NoProfile", "-Command", ps], check=True)


def strip_stale_authenticode(exe_path: str):
    """v1.1.1: Clear a stale Authenticode (Security) directory entry in a PE file.
    WHY: UE copies Epic's signed bootstrap exe, then patches our game icon into it. The resource section
    grows, the old signature bytes are gone, but the PE header still points at them. Store signing then
    fails in pre-processing with 0x800700C1 (bad EXE format). Zeroing that pointer makes a clean unsigned
    exe which the Store signs normally. FLOW: called on every .exe in AppxContent before makeappx."""
    import struct
    with open(exe_path, "r+b") as f:
        data = bytearray(f.read())
        if data[:2] != b"MZ":
            return False
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            return False
        opt = pe + 24
        magic = struct.unpack_from("<H", data, opt)[0]
        dd = opt + (112 if magic == 0x20B else 96)   # data directories start (PE32+ / PE32)
        sec = dd + 4 * 8                               # entry 4 = IMAGE_DIRECTORY_ENTRY_SECURITY
        off, size = struct.unpack_from("<II", data, sec)
        if off == 0 and size == 0:
            return False
        valid = off + size <= len(data) and data[off + 4:off + 6] in (b"\x00\x02", b"\x00\x01")
        if valid:
            return False   # genuine signature at the end of the file -> leave it
        struct.pack_into("<II", data, sec, 0, 0)
        struct.pack_into("<I", data, opt + 64, 0)
        f.seek(0); f.write(data); f.truncate()

    # Recompute exact PE CheckSum via Windows imagehlp so Store signing never sees CheckSum = 0
    import ctypes
    hdr_sum = ctypes.c_uint32()
    chk_sum = ctypes.c_uint32()
    res = ctypes.windll.imagehlp.MapFileAndCheckSumW(exe_path, ctypes.byref(hdr_sum), ctypes.byref(chk_sum))
    if res != 0:
        raise RuntimeError(f"MapFileAndCheckSumW failed ({res}) for {exe_path}")
    with open(exe_path, "r+b") as f:
        f.seek(opt + 64)
        f.write(struct.pack("<I", chk_sum.value))
    print(f"Stripped stale signature pointer & updated PE CheckSum=0x{chk_sum.value:08x}: {exe_path}")
    return True


def write_manifest(exe_rel_path: str):
    manifest = f"""<?xml version="1.0" encoding="utf-8"?>
<Package
  xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10"
  xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10"
  xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"
  IgnorableNamespaces="uap rescap">

  <Identity
    Name="KanakPrabhakar.HazaribaghGaliz"
    Publisher="CN=D47E0796-ADF8-4726-BE39-DCBB2D6B664D"
    Version="2.1.0.0"
    ProcessorArchitecture="x64" />

  <Properties>
    <DisplayName>Hazaribagh Galiz</DisplayName>
    <PublisherDisplayName>KanakPrabhakar</PublisherDisplayName>
    <Logo>Assets\\StoreLogo.png</Logo>
  </Properties>

  <Dependencies>
    <TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.19041.0" MaxVersionTested="10.0.26100.0" />
  </Dependencies>

  <Resources>
    <Resource Language="en-us" />
  </Resources>

  <Applications>
    <Application Id="HazaribaghGalizApp"
      Executable="{exe_rel_path}"
      EntryPoint="Windows.FullTrustApplication">
      <uap:VisualElements
        DisplayName="Hazaribagh Galiz"
        Description="Neon open-world action game set in Neo-Hazaribagh, 2172 (© OpenStreetMap contributors)."
        BackgroundColor="#1A0A34"
        Square150x150Logo="Assets\\Square150x150Logo.png"
        Square44x44Logo="Assets\\Square44x44Logo.png">
        <uap:DefaultTile Wide310x150Logo="Assets\\Wide310x150Logo.png" />
        <uap:SplashScreen Image="Assets\\SplashScreen.png" BackgroundColor="#1A0A34" />
      </uap:VisualElements>
    </Application>
  </Applications>

  <Capabilities>
    <rescap:Capability Name="runFullTrust" />
  </Capabilities>
</Package>
"""
    with open(os.path.join(APPX_STAGE, "AppxManifest.xml"), "w", encoding="utf-8") as f:
        f.write(manifest)


def main():
    if not os.path.exists(BUILD_WIN):
        print(f"ERROR: Packaged build not found at {BUILD_WIN}")
        sys.exit(1)

    exe_name = "HazaribaghGaliz.exe"
    if not os.path.exists(os.path.join(BUILD_WIN, exe_name)):
        # Check nested Windows/HazaribaghGaliz.exe
        for root, _, files in os.walk(BUILD_WIN):
            for fn in files:
                if fn.lower() == "hazaribaghgaliz.exe":
                    exe_name = os.path.relpath(os.path.join(root, fn), BUILD_WIN)
                    break

    if os.path.exists(APPX_STAGE):
        shutil.rmtree(APPX_STAGE)
    os.makedirs(ASSETS_DIR, exist_ok=True)

    # Copy packaged build into AppxContent/, strictly excluding *.pdb debug symbols
    print(f"Staging {BUILD_WIN} -> {APPX_STAGE} (excluding *.pdb)...")
    # v1.1.1: also exclude Engine/Extras/Redist (vc_redist.x64/arm64 installers added by -prereqs). The ARM64
    # installer inside an x64 MSIX makes Store signing fail with 0x800700C1 (bad EXE format) in pre-processing.
    shutil.copytree(BUILD_WIN, APPX_STAGE, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("*.pdb", "Redist", "FileOpenOrder", "Manifest_*.txt", "Saved"))

    # v1.1: proper "HG 2172" voxel-neon game logo. Pre-rendered pixel-exact PNGs live in
    # Store/Assets_HG (made from Data/T_HG_GameIcon_1024.png). Copying them keeps the pixel art crisp;
    # bicubic resizing of the old KP mark is only the fallback if the folder is missing.
    hg_assets = os.path.join(STORE_DIR, "Assets_HG")
    names = ["StoreLogo.png", "Square44x44Logo.png", "Square150x150Logo.png", "Wide310x150Logo.png", "SplashScreen.png"]
    if all(os.path.exists(os.path.join(hg_assets, n)) for n in names):
        for n in names:
            shutil.copy2(os.path.join(hg_assets, n), os.path.join(ASSETS_DIR, n))
        print("Using HG 2172 game logo assets from Store/Assets_HG")
    else:
        resize_png_dotnet(LOGO_PNG, os.path.join(ASSETS_DIR, "StoreLogo.png"), 50, 50)
        resize_png_dotnet(LOGO_PNG, os.path.join(ASSETS_DIR, "Square44x44Logo.png"), 44, 44)
        resize_png_dotnet(LOGO_PNG, os.path.join(ASSETS_DIR, "Square150x150Logo.png"), 150, 150)
        resize_png_dotnet(SPLASH_PNG, os.path.join(ASSETS_DIR, "Wide310x150Logo.png"), 310, 150)
        resize_png_dotnet(SPLASH_PNG, os.path.join(ASSETS_DIR, "SplashScreen.png"), 620, 300)

    # v1.1.1: fix stale signature pointers on every PE in the package before packing
    for root, _, files in os.walk(APPX_STAGE):
        for fn in files:
            if fn.lower().endswith((".exe", ".dll")):
                strip_stale_authenticode(os.path.join(root, fn))

    write_manifest(exe_name)

    if os.path.exists(OUT_MSIX):
        os.remove(OUT_MSIX)

    print(f"Packing MSIX -> {OUT_MSIX}")
    subprocess.run([MAKEAPPX, "pack", "/o", "/d", APPX_STAGE, "/p", OUT_MSIX], check=True)
    print(f"MSIX created: {OUT_MSIX} ({os.path.getsize(OUT_MSIX) / (1024*1024):.1f} MB)")


if __name__ == "__main__":
    main()
