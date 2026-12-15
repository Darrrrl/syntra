# Session B status (UI, Instruments & Content)

## Done
- M0: content research. `content/manifest.json` (49 entries), `scripts/fetch_content.py` (`fetch`, `validate`, `hash`, `credits`), `docs/licenses/THIRD_PARTY.md` (generated), `tests/content/`.

## In progress
- (waiting for A's M0 build)

## Next
- M0: LookAndFeel skeleton and i18n setup once A's M0 build lands.
- M1: main window shell, channel rack, sampler, synth.

## Known issues
- Differences from PLAN §9 found while verifying licenses and releases:
  - Cardinal: the panels contain non-commercial and no-derivatives artwork, so it is link-only.
  - Discord SFZ GM Bank: 131 of 149 `.sfz` files state no license, so it is not shipped.
  - AVL Drumkits is CC-BY-SA-3.0, not 4.0.
  - Airwindows Consolidated, Vitalium, ZynAddSubFX and x42 have no official binary we can pin. They are marked `source` and are not shipped until somebody builds them.
  - sfizz has no official Linux plugin binary, LSP is Linux only, Geonkick has no macOS build.
  - Spitfire LABS is now delivered through Splice INSTRUMENT.
- The bundled plugins are about 590 to 920 MB of downloads per OS, of which Surge XT is about 300 to 440 MB.
- Odin 2 and Monique are published under moving release tags. If upstream replaces a file, `fetch` fails with a 404 or a checksum mismatch.
- Not every upstream archive contains its license text, so the installer has to add it.
- Windows `.exe` installers were only checked for size and checksum, their contents were not inspected.
