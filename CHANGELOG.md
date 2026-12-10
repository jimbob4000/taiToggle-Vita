# Changelog

The version is set in `VERSION`.

## 1.0.0

First release.

- Lists the plugins in the tai config (`ux0:tai/config.txt` if there is one, otherwise `ur0:tai/config.txt`), A to Z, with the section each is under.
- Switches each one on or off by adding or removing the `#` at the start of its line; nothing else in the file changes. A backup is saved first and the result is checked after writing.
- Shows essential plugins (HENkaku, taiHEN, storage drivers, the compatibility pack) without a checkbox, so they can't be switched off by mistake.
