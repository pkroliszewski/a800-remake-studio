# Portable players and the A8RS v1 format

The developer tools compile an ARS1 source directory into a single data file. Players can use the same file offline without Python. A package contains compiled artwork, presentation rules and a cartridge fingerprint. Keep the actual cartridge separate. Use only trusted packages. The digests detect corruption and identify compatible cartridges. They do not authenticate authors.

## Play

**You must provide your own ROM.** No game ROM is included. The library displays **Artwork for** followed by the game name from `metadata.originalGame.title`. For packages without that field, it uses the package title.

On macOS 14 or newer on Apple Silicon, open the locally built DMG, drag A800 Remake Studio to Applications and launch it. Select **Scan ROM folder**. Studio searches subfolders for raw cartridge bytes and remembers matching paths. Rescan after moving files. Settings use the existing Studio profile in Application Support. Recordings go to `~/Movies/A800 Remake Studio/recordings`.

On Android ARM64, install the locally signed APK and select a cartridge or a folder through the system picker. Choose a dedicated ROM subfolder. The app keeps copies of matching files in its private storage. Use **Start**, the directional pad and **Fire** to play. **View** switches display modes and **Exit** returns to the library. This prototype does not implement desktop menus or MP4 recording.

On macOS and Android, the library labels packages **Built-in** or **Imported**. To remove an imported package, click its trash icon and confirm **Move to Trash** on macOS or **Remove** on Android. Android deletes only the app’s private copy. This keeps your cartridge, its saved location and any built-in edition. Importing an exact copy of a built-in package skips the duplicate. A different edition can coexist with the built-in one.

Both players include the H.E.R.O. artwork package. Use **Import** to install an additional trusted package. A repeated import with the same package ID replaces the previous imported copy. Select a specific entry if several packages use the same cartridge. Scans match raw files up to 32 MiB by SHA-256 regardless of filename. Extract archives first. No remote ROM search or upload takes place.

**Check for updates** requests the latest public GitHub release on demand. Stable tags use `vMAJOR.MINOR.PATCH` or the same numbers without a prefix. A missing release is reported separately. Use the releases link to review and install updates manually. No executable is downloaded or run by the checker.

## About and credits

Open the application menu or **Studio** in the macOS library, or **Studio menu** on Android. About identifies the creator and the installed build. Credits links to the public Sponsors Hall of Fame. The GitHub and sponsorship links open externally. License texts and credits are bundled and work offline. Select **Licenses & Third-Party Notices** to see the components for your platform.

Use the information button next to a game to read package details. Studio displays package metadata as plain text. It does not open package URLs or run content from these fields.

## Build from the repository root

Follow the [source installation instructions](../README.md#installation) first. Both build scripts regenerate and validate the H.E.R.O. package. Only the listed examples are bundled.

```bash
studio/bundles.sh
python3 -B studio/pack.py build examples/hero dist/custom.a8rs --title H.E.R.O.
python3 -B studio/pack.py inspect dist/custom.a8rs
python3 -B studio/pack.py scan dist/packages local
python3 -B studio/run.py --games dist/packages --rom local/hero.rom -xl-rev altirra -basic-rev altirra -pal
python3 -B studio/run.py --package dist/custom.a8rs --check
```

Automatic CLI selection rejects duplicate matches. The explicit package option also supports replay. Build tools still accept source folders.

### macOS

Use the Apple Silicon toolchain, Swift 5.10, Homebrew SDL2-compat and SDL3, libpng and LAME. Run `ports/macos/build.sh` for `dist/A800RS-arm64.dmg`. Set `VERIFY_ROMS="$PWD/local"` before the command to run the H.E.R.O. cartridge headlessly with the bundled libraries before imaging. The build signs locally with an ad hoc identity. It has no Developer ID signature or notarization.

### Android

The tested build host is Apple Silicon with Android Studio's JDK, SDK platform 35, build tools 35.0.1, NDK 28.0.12916984 and CMake 3.22.1. Set ANDROID_HOME and JAVA_HOME for nonstandard installations. On a clean checkout, run `python3 -B adapters/atari800/bootstrap.py` first to build the host validation tools. Run `ports/android/build.sh` to produce `dist/A800RS-arm64.apk`. The first build downloads pinned SDL2 and libpng source archives. To build offline, place matching archives in `build/deps/sdl.tar.gz` and `build/deps/png.tar.xz`. Keep the local test keystore under build/android for reinstalling over earlier local builds. Never use this debug key for publication. The declared minimum API is 26. The emulator test target is API 35.

## Wire format

All sizes are in bytes. Maximum package size is 128 MiB. The first eight bytes are hexadecimal `41 38 52 53 01 00 00 00`. A little-endian uint32 gives the length of the UTF-8 JSON header, from 1 to 16384. Concatenated binary slots follow immediately in declared order without padding.

| Field | Meaning |
| --- | --- |
| id | Up to 64 lowercase alphanumeric, dash, dot or underscore characters, starting with a letter or digit |
| title | Printable display name up to 96 characters |
| sha256 | Lowercase SHA-256 of the required raw cartridge |
| cartType | Atari800 cartridge type from 1 to 255 |
| renderer | scene4 or bands4 |
| gains | Empty for scene4, two integers from 0 to 256 for bands4 |
| files | Ordered records with slot, positive size and lowercase sha256 |

The scene4 slot is SCENE. The bands4 slots are PLAN, FIELD, STYLE, POSES, PATTERNS, ATLAS, TEXTURE, BARRIER, SECONDARY, GALLERY and DEEP. Either renderer can append VIEW. Slot names come from a fixed list. There are no filesystem paths or script hooks. Players verify the payloads before launch. The reference compiler and reader live in [portable.py](../packages/portable.py).

## Optional package metadata

Starting with Studio 0.2.2, an ARS1 manifest can include this optional object. Every field is optional. The compiler copies it into the A8RS header. Older packages without this object continue to work. Use Studio 0.2.2 or newer for packages containing it.

```json
{
  "metadata": {
    "author": "Przemysław Króliszewski",
    "version": "0.2.2",
    "homepage": "https://github.com/pkroliszewski/a800-remake-studio",
    "credits": ["Replacement artwork by Przemysław Króliszewski"],
    "originalGame": {"title": "H.E.R.O."}
  }
}
```

Set `artworkLicense` to the applicable terms when known. The player does not infer a separate artwork license. The `originalGame` object can also contain `publisher` and an integer `year` between 1 and 9999. The compiler accepts up to 32 credits, 512 printable characters per string and 16 KiB for the entire header.

## Source archive

About names the matching project source archive. Build from a reviewed clean commit and place the archive alongside the DMG and APK. Include the relevant dependency sources and notices in your release review. The repository link may point to a later revision.

```bash
version=$(cat VERSION)
git archive --format=zip --prefix="A800RS-$version/" -o "dist/A800RS-$version-source.zip" HEAD
```

## Release plan

1. Keep v1 compatible across the CLI and both native readers with shared valid and malformed fixtures. Add a Windows launcher and renderer build using the same fixtures.
2. Test physical Android devices, controller input, audio latency, resume, large screens and 16 KiB memory pages. Add mobile recording separately.
3. Before public distribution, review third-party licenses and corresponding sources, sign and notarize the Mac app, configure Android release signing, and publish versioned artifacts with checksums. Test the live update prompt against the first stable GitHub release.
