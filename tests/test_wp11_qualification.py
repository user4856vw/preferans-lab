"""Offline unit controls for the additional 0.4.5 upgrade observer."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.dont_write_bytecode = True

from tools.release_engineering.common import Rejected
from tools.wp11_045_upgrade import DELIVERED_045, SESSION, same_retained_files, verify_upgrade_inputs


class QualificationInputs(unittest.TestCase):
    def setUp(self):
        self.product = {**DELIVERED_045, "version_name": "0.4.6", "version_code": 13}

    def test_exact_delivered_predecessor_and_higher_version(self):
        verify_upgrade_inputs(DELIVERED_045, self.product)

    def test_substitute_predecessor_or_wrong_valid_identity_is_rejected(self):
        for field in ("sha256", "certificate", "application_id", "version_name", "version_code"):
            altered = {**DELIVERED_045, field: "foreign"}
            with self.subTest(field=field), self.assertRaises(Rejected):
                verify_upgrade_inputs(altered, self.product)

    def test_candidate_update_must_increase_version_and_keep_identity(self):
        for field, value in (("version_code", 12), ("version_name", "0.4.5"), ("application_id", "foreign"),
                             ("certificate", "0" * 64)):
            with self.subTest(field=field), self.assertRaises(Rejected):
                verify_upgrade_inputs(DELIVERED_045, {**self.product, field: value})

    def test_restore_cannot_discard_or_replace_existing_archive_data(self):
        before = {SESSION: "original-snapshot", "files/training-record.json": "original-training"}
        after = {**before, SESSION: "equivalent-serialized-snapshot"}
        same_retained_files(before, after)
        with self.assertRaisesRegex(Rejected, "training-record.json"):
            same_retained_files(before, {SESSION: after[SESSION]})
        with self.assertRaisesRegex(Rejected, "training-record.json"):
            same_retained_files(before, {**after, "files/training-record.json": "changed"})


if __name__ == "__main__":
    unittest.main()
