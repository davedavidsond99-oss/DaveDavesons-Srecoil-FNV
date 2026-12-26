Davesons Srecoil 1.1.1 - source code
====================================

You don't need this to play. Download the main file instead.

What's here
  srecoil.cpp   the code for srecoil.dll, which moves the gun and steers the bullets
  make_esp.py   makes Srecoil.esp: the perks, the laser module and its note, and the values the scripts and the DLL share
  k32.def       the Windows functions the DLL uses. The build turns it into a small library file, k32.lib
  build.sh      builds both files
  LICENSE  the GNU General Public License, version 3

The game scripts, MCM menu and settings aren't here, because they are plain text in the main file:
  NVSE/plugins/scripts, NVSE/user_defined_functions/Srecoil, MCM, menus and config
The models and textures are in the main file too, under meshes/Srecoil and textures/Srecoil

How to build
  1. Install LLVM (clang, lld and llvm-dlltool) and Python 3. Built with LLVM 18.
     The Windows SDK, Visual Studio and the xNVSE source code are not needed.
  2. Run build.sh. It works on Linux. On Windows, use WSL, or type the commands inside it yourself.
  3. Copy srecoil.dll to Data/NVSE/plugins and Srecoil.esp to Data.

The DLL will differ from the released one by a few bytes, because the build time is stored inside it.

Licence
  Copyright (C) 2026 DaveDaveson1
  The source code in this folder, and the srecoil.dll and Srecoil.esp built from it, are under the
  GNU General Public License, version 3 (GPL-3.0). You may use, change and share them. If you share
  a changed version, it has to be under the same licence, with its source code available.
  LICENSE has the full terms.
