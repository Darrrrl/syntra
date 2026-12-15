from __future__ import annotations

import contextlib
import copy
import hashlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from typing import Any
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))

import fetch_content as content

PAYLOAD: bytes = b"syntra test payload"
VALID_ENTRY: dict[str, Any] = {
    "id": "test-kit",
    "name": "Test Kit",
    "kind": "samples",
    "version": "1.0",
    "homepage": "https://example.org/",
    "license": "CC0-1.0",
    "licenseUrl": "https://example.org/license",
    "redistributable": True,
    "delivery": "core",
    "linuxAvailable": True,
    "downloads": [
        {
            "platform": "any",
            "url": "https://example.org/kit.zip",
            "size": len(PAYLOAD),
            "sha256": hashlib.sha256(PAYLOAD).hexdigest(),
        }
    ],
}


def entry_with(**changes: Any) -> dict[str, Any]:
    entry: dict[str, Any] = copy.deepcopy(VALID_ENTRY)
    entry.update(changes)
    return entry


def manifest_of(*entries: dict[str, Any]) -> dict[str, Any]:
    return {"schemaVersion": 1, "verified": "2026-12-15", "entries": list(entries)}


class RepositoryManifestTest(unittest.TestCase):
    def setUp(self) -> None:
        self.manifest: dict[str, Any] = content.load_manifest(content.MANIFEST_PATH)

    def test_is_valid(self) -> None:
        self.assertEqual(content.validate_manifest(self.manifest), [])

    def test_credits_are_up_to_date(self) -> None:
        self.assertEqual(content.CREDITS_PATH.read_text(encoding="utf-8"), content.render_credits(self.manifest))

    def test_core_content_works_on_every_platform(self) -> None:
        core: list[dict[str, Any]] = [entry for entry in self.manifest["entries"] if entry["delivery"] == "core"]
        self.assertTrue(core)
        for entry in core:
            self.assertIn("any", [download["platform"] for download in entry["downloads"]])


class ValidationTest(unittest.TestCase):
    def assert_rejected(self, **changes: Any) -> None:
        self.assertTrue(content.validate_entry(entry_with(**changes)), changes)

    def test_accepts_valid_entry(self) -> None:
        self.assertEqual(content.validate_entry(VALID_ENTRY), [])

    def test_rejects_bad_entries(self) -> None:
        self.assert_rejected(id="../escape")
        self.assert_rejected(kind="unknown")
        self.assert_rejected(homepage="http://example.org/")
        self.assert_rejected(redistributable=False)
        self.assert_rejected(downloads=[])
        self.assert_rejected(license="GPL-3.0-only")
        self.assert_rejected(license="CC-BY-4.0")
        self.assert_rejected(typo=True)

    def test_rejects_missing_hash(self) -> None:
        download: dict[str, Any] = {**VALID_ENTRY["downloads"][0], "sha256": None}
        self.assert_rejected(downloads=[download])

    def test_rejects_duplicate_ids(self) -> None:
        self.assertTrue(content.validate_manifest(manifest_of(VALID_ENTRY, VALID_ENTRY)))

    def test_rejects_unusable_file_names(self) -> None:
        for url in ("https://example.org/", "https://example.org/..", "https://example.org/%2e%2e%2f"):
            with self.assertRaises(content.ContentError):
                content.file_name(url)


class SelectionTest(unittest.TestCase):
    def setUp(self) -> None:
        linux: dict[str, Any] = {**VALID_ENTRY["downloads"][0], "platform": "linux-x64"}
        self.manifest: dict[str, Any] = manifest_of(
            VALID_ENTRY,
            entry_with(id="linux-only", delivery="bundle", downloads=[linux]),
            entry_with(id="extra", delivery="optional"),
            entry_with(id="freeware", delivery="vendor", redistributable=False, downloads=[]),
        )

    def select(self, ids: list[str], optional: bool, target: str) -> list[str]:
        return [entry["id"] for entry, _ in content.select_downloads(self.manifest, ids, optional, {target})]

    def test_defaults_to_installer_content_for_the_platform(self) -> None:
        self.assertEqual(self.select([], False, "linux-x64"), ["test-kit", "linux-only"])
        self.assertEqual(self.select([], False, "macos"), ["test-kit"])

    def test_optional_content_is_opt_in(self) -> None:
        self.assertIn("extra", self.select([], True, "macos"))
        self.assertEqual(self.select(["extra"], False, "macos"), ["extra"])

    def test_refuses_vendor_unknown_and_unavailable_content(self) -> None:
        for content_id in ("freeware", "nothing", "linux-only"):
            with self.assertRaises(content.ContentError):
                self.select([content_id], False, "macos")


class FetchTest(unittest.TestCase):
    def setUp(self) -> None:
        directory: tempfile.TemporaryDirectory[str] = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root: Path = Path(directory.name)
        self.cache: Path = self.root / "cache"
        self.source: Path = self.root / "kit.zip"
        self.source.write_bytes(PAYLOAD)

        self.entry: dict[str, Any] = copy.deepcopy(VALID_ENTRY)
        self.download: dict[str, Any] = self.entry["downloads"][0]
        self.download["url"] = self.source.as_uri()

        silence = contextlib.redirect_stdout(io.StringIO())
        silence.__enter__()
        self.addCleanup(silence.__exit__, None, None, None)

    def test_downloads_and_verifies(self) -> None:
        target: Path = content.fetch(self.entry, self.download, self.cache)
        self.assertEqual(target, self.cache / "test-kit" / "kit.zip")
        self.assertEqual(target.read_bytes(), PAYLOAD)

    def test_uses_cache(self) -> None:
        content.fetch(self.entry, self.download, self.cache)
        with mock.patch.object(content, "transfer") as transfer:
            content.fetch(self.entry, self.download, self.cache)
            transfer.assert_not_called()

    def test_replaces_corrupt_cache_file(self) -> None:
        target: Path = content.fetch(self.entry, self.download, self.cache)
        target.write_bytes(b"corrupt")
        self.assertEqual(content.fetch(self.entry, self.download, self.cache).read_bytes(), PAYLOAD)

    def test_mismatch_leaves_nothing_behind(self) -> None:
        self.source.write_bytes(b"tampered")
        with self.assertRaises(content.ContentError):
            content.fetch(self.entry, self.download, self.cache)

        self.assertEqual(list((self.cache / "test-kit").iterdir()), [])

    def test_retries_then_gives_up(self) -> None:
        with (
            mock.patch.object(content, "transfer", side_effect=ConnectionError("down")) as transfer,
            mock.patch.object(content.time, "sleep"),
            self.assertRaises(content.ContentError),
        ):
            content.fetch(self.entry, self.download, self.cache)

        self.assertEqual(transfer.call_count, content.ATTEMPTS)

    def test_hash_fills_missing_values(self) -> None:
        self.download.update(size=None, sha256=None)
        manifest: dict[str, Any] = manifest_of(self.entry)
        manifest_path: Path = self.root / "manifest.json"

        content.fill_hashes(manifest, manifest_path, self.cache)
        saved: dict[str, Any] = json.loads(manifest_path.read_text(encoding="utf-8"))["entries"][0]["downloads"][0]
        self.assertEqual((saved["size"], saved["sha256"]), (len(PAYLOAD), hashlib.sha256(PAYLOAD).hexdigest()))


if __name__ == "__main__":
    unittest.main()
