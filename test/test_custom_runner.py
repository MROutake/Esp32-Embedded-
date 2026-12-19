"""CppUTest fuer `pio test`.

PlatformIO bringt CppUTest nicht mit (nur Unity, GoogleTest, Doctest). Mit
`test_framework = custom` laedt `pio test` diese Datei. Sie
  1. linkt gegen die installierte CppUTest-Bibliothek (Paket `cpputest`),
  2. liest die Ausgabe von CppUTest im Modus -v (eine Zeile je Test) und
     meldet jeden Test einzeln an PlatformIO.

Erwartete Ausgabe (main.cpp haengt -v an):
    TEST(Gruppe, Name) - 0 ms
    TEST(Gruppe, Name)
    datei.cpp:42: error: Failure in TEST(Gruppe, Name)
        expected <1>
     - 0 ms
    IGNORE_TEST(Gruppe, Name) - 0 ms
    OK (12 tests, ...)   bzw.   Errors (2 failures, ...)
"""

import re

import click

from platformio.test.result import TestCase, TestCaseSource, TestStatus
from platformio.test.runners.base import TestRunnerBase

TEST_RE = re.compile(r"^(?P<ignore>IGNORE_)?TEST\((?P<group>[^,]+),\s*(?P<name>[^)]+)\)(?P<rest>.*)$")
FAILURE_RE = re.compile(r"^(?P<file>.+?):(?P<line>\d+): error: (?P<msg>.*)$")
DURATION_RE = re.compile(r"-\s*\d+\s*ms\s*$")
SUMMARY_RE = re.compile(r"^(OK|Errors) \(")


class CustomTestRunner(TestRunnerBase):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self._case = None

    def configure_build_env(self, env):
        env.Append(LIBS=["CppUTestExt", "CppUTest"])
        return env

    def _finish_case(self):
        case, self._case = self._case, None
        if not case:
            return
        test_case = TestCase(
            name=case["name"],
            status=case["status"],
            message="\n".join(case["message"]).strip() or None,
            source=case["source"],
            stdout="".join(case["stdout"]).strip(),
        )
        self.test_suite.add_case(test_case)
        if not self.options.verbose:
            click.echo(test_case.humanize())

    def on_testing_line_output(self, line):
        if self.options.verbose:
            click.echo(line, nl=False)
        text = line.rstrip("\n")

        match = TEST_RE.match(text.strip())
        if match:
            self._finish_case()
            self._case = {
                "name": "%s/%s" % (match["group"].strip(), match["name"].strip()),
                "status": TestStatus.SKIPPED if match["ignore"] else TestStatus.PASSED,
                "message": [],
                "source": None,
                "stdout": [line],
            }
            if DURATION_RE.search(match["rest"]):
                self._finish_case()
            return

        if SUMMARY_RE.match(text):
            self._finish_case()
            self.test_suite.on_finish()
            return

        if not self._case:
            return
        self._case["stdout"].append(line)

        failure = FAILURE_RE.match(text.strip())
        if failure:
            self._case["status"] = TestStatus.FAILED
            if not self._case["source"]:
                self._case["source"] = TestCaseSource(failure["file"], int(failure["line"]))
            return
        if DURATION_RE.match(text.strip()):
            self._finish_case()
            return
        if self._case["status"] == TestStatus.FAILED and text.strip():
            self._case["message"].append(text.strip())
