import unittest
from tools.release_guard import validate, check_progress

class GuardTest(unittest.TestCase):
    def graph(self):
        return dict(implementation=[],readiness=["implementation"],build=["readiness"],artifact=["build"],device=["artifact"])
    def test_valid(self):
        validate(self.graph())
    def test_cycle(self):
        g=self.graph();g["readiness"].append("artifact")
        with self.assertRaises(ValueError): validate(g)
    def test_missing_gate(self):
        g=self.graph();g["artifact"]=[]
        with self.assertRaises(ValueError): validate(g)
    def test_no_progress(self):
        with self.assertRaises(ValueError): check_progress({"commit":"a"},{"commit":"a"})
    def test_false_pass(self):
        with self.assertRaises(ValueError): check_progress({},{"commit":"b","test_status":"PASS"})
    def test_repeated_blocker(self):
        with self.assertRaises(ValueError): check_progress({"blocker":"x"},{"commit":"b","blocker":"x"})
    def test_progress(self):
        check_progress({"commit":"a"},{"commit":"b","test_status":"PASS","command":"test","execution_record":"log","source_sha":"b"})

if __name__ == "__main__": unittest.main()
