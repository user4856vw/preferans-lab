"""Emit individual unit and local fault-injection outcomes with unittest."""
import io
from pathlib import Path
import sys
import unittest

from .common import require
from .contract import Contract


class Results(unittest.TextTestResult):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.outcomes = {}

    def outcome(self, test, status, reason=None):
        name = test.id().rsplit(".", 1)[-1]
        if name.startswith("test_FI_"):
            name = name.removeprefix("test_").replace("_", "-")
        require(name not in self.outcomes, f"duplicate test result: {name}")
        self.outcomes[name] = {"status": status, "details": [test.id(), *([reason] if reason else [])]}

    def addSuccess(self, test):
        super().addSuccess(test)
        self.outcome(test, "pass")

    def addFailure(self, test, err):
        super().addFailure(test, err)
        self.outcome(test, "fail", str(err[1]))

    def addError(self, test, err):
        super().addError(test, err)
        self.outcome(test, "fail", str(err[1]))

    def addSkip(self, test, reason):
        super().addSkip(test, reason)
        self.outcome(test, "skip", reason)


def run():
    from .cli import write_results
    suite = unittest.defaultTestLoader.discover("tests", pattern="test_atomic_release.py")
    report = unittest.TextTestRunner(stream=sys.stdout, verbosity=2, resultclass=Results).run(suite)
    expected = Contract(Path("release/atomic/contract-v1.json")).scopes["fault"]
    require(report.outcomes.keys() == expected, "fault test inventory differs from the mandatory contract")
    write_results(report.outcomes)
    return 0 if report.wasSuccessful() else 1
