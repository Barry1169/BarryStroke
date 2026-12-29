# Templates

`NewPlugin/` is a working OpenFX effect (a pass-through with one Opacity control)
that new plugins start from. It reuses the shared helpers in `../Shared`, so a new
plugin writes only its own parameters, render maths and identity.

To create one:

```
python3 DaVinciPlugins/Templates/new-plugin.py MyEffect
```

This copies `NewPlugin/` to `Plugins/MyEffect`. Then follow the next steps the
script prints. The template's own README explains each file.

The full steps, including build, test, install and the rules that must not change
after release, are in [`../docs/ADDING-A-PLUGIN.md`](../docs/ADDING-A-PLUGIN.md).
