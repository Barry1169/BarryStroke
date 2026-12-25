BarryStroke
===========

An automatic stroke (outline) for anything with transparency, for DaVinci
Resolve. Put it on a clip with an alpha channel - a PNG, a graphic, a title, an
alpha output from another effect - and it finds the outline by itself. No shapes,
no points, no masks to draw.

This zip contains the plugin itself, not an installer. Use it if you would rather
copy the file into place by hand, or if you are installing on a machine where you
cannot run an .exe.

If you want the one-click way, download BarryStroke_<version>_Setup.exe from the
same release page instead and run that. It does all of the below for you.


What is inside this zip
-----------------------

    BarryStroke.ofx.bundle          <- the plugin. This whole folder is what you install.
        Contents/
            Info.plist              <- tells the host this is a plugin bundle
            Win64/
                BarryStroke.ofx     <- the actual plugin

Do not move the .ofx file out of that folder on its own. The host looks for it at
exactly that path inside the bundle; a loose .ofx copied somewhere will not load.


How to install (Windows)
------------------------

1. Copy the whole "BarryStroke.ofx.bundle" folder.

2. Paste it into:

       C:\Program Files\Common Files\OFX\Plugins

   That folder needs Administrator rights, so Windows will ask for permission
   when you copy into it. That is expected.

   If the "OFX" folder does not exist, create it: inside Common Files, make a
   folder called "OFX", then inside that one called "Plugins".

3. If you already had an older BarryStroke installed, delete the old
   "BarryStroke.ofx.bundle" folder first. Leaving both in place means two copies
   of the plugin exist and you cannot tell which one Resolve loaded.

4. Restart DaVinci Resolve.

5. In Resolve, look in Effects -> Open FX -> BarryOFXPlugin -> BarryStroke.


How to check it worked
----------------------

Select a clip, apply BarryStroke, and look at the Inspector. The plugin version is
shown there and should match the version in the zip's file name, for example 2.1.3.

If it shows an older version, an old copy is still installed. Find
BarryStroke.ofx.bundle in the folder above, delete it, and paste this one in.

If BarryStroke does not appear in the effects list at all:

  - Confirm you copied the .bundle folder itself, not just the .ofx file inside it.
  - Confirm the path is exactly C:\Program Files\Common Files\OFX\Plugins
    (some hosts also read C:\Program Files\Common Files\OFX\Plugins64).
  - Restart Resolve completely - it only scans for plugins at startup.


How to uninstall
----------------

Delete this folder:

    C:\Program Files\Common Files\OFX\Plugins\BarryStroke.ofx.bundle

Then restart DaVinci Resolve.


Linux and macOS
---------------

The Windows .ofx in this zip will not load on Linux or macOS - they need a build
made for those systems. Download the Linux tarball from the same release page and
extract it into ~/.OFX/Plugins instead.

There is a macOS build when GitHub's macOS runners are available; if no
"macOS" file is listed on the release page, build it yourself with
./build-install.sh --user from the source. Instructions are in the README.


Requirements
------------

  - 64-bit Windows 10 or newer
  - DaVinci Resolve 18 or newer
  - The project must be 32-bit float for the plugin to render. If the plugin is
    applied but you see no stroke, check the timeline's processing depth
    (Project Settings -> Master Settings -> Video Monitoring / Processing).

Nothing else needs installing. The C++ runtime is built into the plugin.


Licence
-------

BarryStroke is released under the MIT licence. The full text is in the file
LICENSE in this folder. In short: you may use it, modify it and redistribute it,
including commercially, provided the copyright notice and licence text stay with
it. It comes with no warranty.


Source and support
------------------

  https://github.com/Barry1169/BarryStroke

Problems, questions, or a plugin that will not show up: open an issue at
https://github.com/Barry1169/BarryStroke/issues
