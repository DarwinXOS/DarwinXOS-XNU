# CoreFoundation and Foundation

`build.py` builds both frameworks from the [Darling](https://github.com/darlinghq/darling) project's sources,
downloaded at a fixed commit by `fetch.sh`. Nothing of them is stored in this repository.

- Licences: CoreFoundation files are Apple's under the APSL; most of Foundation is Darling's (and Apportable's)
  under the MPL 2.0 or similar. Each file says which in its header. Keep these notices.
- Functions that DarwinX does not have yet are placeholders. Calling one prints `missing: <name>` and stops.
  Write the real function in `userland/libsystem_cf.c` and the placeholder disappears.
- `out/darwin/*-missing.c` lists all placeholders after a build.
