BarryStroke
===========

An automatic stroke (outline) for anything with transparency, for DaVinci
Resolve. Put it on a clip with an alpha channel and it finds the outline by
itself. No shapes, no points, no masks to draw.

This tarball contains the plugin itself. There is no installer for Linux; it is
a copy into the folder Resolve reads.


What is inside
--------------

    BarryStroke.ofx.bundle          <- the plugin. This whole folder is what you install.
        Contents/
            Info.plist              <- tells the host this is a plugin bundle
            Linux-x86-64/
                BarryStroke.ofx     <- the actual plugin (an ELF shared object)

Do not move the .ofx out of that folder on its own. The host looks for it at
exactly that path inside the bundle.


How to install
--------------

Resolve on Linux only loads third-party OFX plugins from your own home folder,
NOT from /usr/OFX/Plugins. So:

    mkdir -p ~/.OFX/Plugins
    tar -xzf BarryStroke-<version>-Linux-x86_64.tar.gz -C ~/.OFX/Plugins

That puts it at ~/.OFX/Plugins/BarryStroke.ofx.bundle. Then restart Resolve.

If an older BarryStroke.ofx.bundle was already there, remove it first:

    rm -rf ~/.OFX/Plugins/BarryStroke.ofx.bundle

In Resolve, look in Effects -> Open FX -> BarryOFXPlugin -> BarryStroke.


If it does not appear
---------------------

Check the shared library is present and executable:

    ls -l ~/.OFX/Plugins/BarryStroke.ofx.bundle/Contents/Linux-x86-64/

Then check the plugin's own dependencies - the usual failure is a system libstdc++
older than the one it was built against:

    ldd ~/.OFX/Plugins/BarryStroke.ofx.bundle/Contents/Linux-x86-64/BarryStroke.ofx | grep "not found"

If that lists anything, the build is too new for the system. Build from source
instead (see the README in the repository), which uses your own compiler.

Also: extracting a Windows .zip on Linux can drop the executable bit, which stops
the plugin loading silently. If it is not executable:

    chmod +x ~/.OFX/Plugins/BarryStroke.ofx.bundle/Contents/Linux-x86-64/BarryStroke.ofx

That is why this download is a .tar.gz and not a .zip.


Requirements
------------

  - 64-bit x86-64 Linux
  - DaVinci Resolve 18 or newer
  - A libstdc++ at least as new as the build (Ubuntu 22.04 era or newer)
  - The project must be 32-bit float for the plugin to render. If it is applied
    but you see no stroke, check the timeline's processing depth.


Licence
-------

BarryStroke is released under the MIT licence. The full text is in the file
LICENSE in this folder. In short: you may use it, modify it and redistribute it,
including commercially, provided the copyright notice and licence text stay with
it. It comes with no warranty.


Source and support
------------------

  https://github.com/Barry1169/BarryStroke/issues
