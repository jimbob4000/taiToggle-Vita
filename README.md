# taiToggle

A PS Vita app that lists the plugins in your taiHEN config and lets you switch each one on or off.

<p><img src="docs/screenshots/main.jpg" width="70%" alt="taiToggle: the plugin list"></p>

## What it does

- Lists every plugin line in your tai config (`ux0:tai/config.txt` if you have one, otherwise `ur0:tai/config.txt`), A to Z, with the section it's under: `*KERNEL`, `*main` (LiveArea), `*ALL` (every app) or a title ID.
- Cross switches a plugin on or off (essential plugins are locked; see below); Square saves; Triangle shows its full path and what its section means; Circle exits.
- A plugin is switched off by putting `#` at the start of its line, and back on by taking it away. **Nothing else in the file changes**: sections, comments, order and line endings stay as they were.
- Before saving it writes a backup, `config_taiToggle_backup.txt`, next to the tai config. After saving it reads the file back and checks that only those lines changed. If the check fails, it puts the original back.
- Changes apply after a restart, and the app offers to restart the Vita once it has saved.

Requires HENkaku/taiHEN.

## Essential plugins

These are shown without a checkbox, marked *essential*, and taiToggle never changes their lines. Without them the Vita may not start properly, the memory card may disappear, or games may stop starting:

| Plugin | Why |
|---|---|
| `henkaku.suprx`, `henkaku.skprx`, `taihen.skprx` | HENkaku and taiHEN themselves |
| `storagemgr`, `gamesd`, `usbmc`, `yamt*`, `sd2vita*` | storage drivers (SD2Vita, USB): without them `ux0:` can disappear |
| `0syscall6`, `repatch*`, `reF00D` | the compatibility pack: newer games need it |
| `nonpdrm*`, `nopsmdrm*` | NoNpDrm and NoPsmDrm |

Matching is by file name, ignoring case, in any section and folder. An essential plugin loaded in several sections, like `henkaku.suprx` in `*main`, `*NPXS10015` and `*NPXS10016`, is shown as one row with all its sections. Every other plugin has one row per line, so switching a row changes exactly one line.

Not listed at all: a switched-off line that would do nothing if switched on, because it's a kernel plugin (`.skprx`) outside `*KERNEL`, a user plugin (`.suprx`) under it, or a second copy of a line that's already on in the same section.

If you need to change one of these, edit the tai config yourself, with VitaShell for example.

## Need to know

- **Restart after changes.** Kernel plugins only load at start-up, and user plugins are read when an app starts.
- **If the Vita doesn't start properly** after a change, hold **L** while powering on to start without plugins. Then switch the plugin back on or off, or copy `config_taiToggle_backup.txt` over the tai config.
- Turning a line on removes its `#` and any spaces after it: `# ur0:tai/x.suprx` becomes `ur0:tai/x.suprx`.
- **AI notice:** the app was written by Claude (Anthropic) and tested on a real PS Vita.

## Install

Install `taiToggle-x.y.z.vpk` with VitaShell or any VPK installer. Its title ID is `TAITOGGLE`.

## Test mode

Create an empty file `ux0:data/taiToggle/test` and put a copy of your tai config at `ux0:data/taiToggle/taitest/config.txt`. The app then shows TEST MODE and reads and writes only that copy. Delete the `test` file to go back to the real tai config.

## Versions

Set in the `VERSION` file (`MAJOR.MINOR.PATCH`). Minor and patch stay 0–9 because the Vita's app version is `XX.YY`, so 1.2.3 is `01.23`. Releases are tagged `vX.Y.Z`, and changes are listed in [CHANGELOG.md](CHANGELOG.md).

## Building

Needs [VitaSDK](https://vitasdk.org) with `$VITASDK` set.

```
./release.sh      # tests, then dist/: the VPK and licences
./build.sh        # the app only: build-vita/taiToggle.vpk
make -C test      # host tests for the tai config parts (macOS or Linux)
```

## Credits

**Libraries**
- [vita2d](https://github.com/xerpi/libvita2d) by xerpi (MIT): drawing.
- [VitaSDK](https://vitasdk.org): toolchain, system headers and stubs.

**Artwork**
- App icon: "toggle_on" from Google's [Material Symbols](https://fonts.google.com/icons) (Apache License 2.0).
- Text uses the Vita's own system font.

**Based on** the companion app of [Return to Launcher](https://github.com/jimbob4000/Vita-Return-to-Launcher): its look, dialogs and safe file writing.

**Runs on** [taiHEN](https://github.com/yifanlu/taiHEN) and HENkaku by Team molecule.

**Written by** Claude, by Anthropic, working with jimbob4000, who designed the app and tested it on hardware.

## Licence

MIT: see [LICENSE](LICENSE). Third-party licences: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
