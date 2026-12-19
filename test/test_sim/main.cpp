// CppUTest-Einstieg. "-v" erzwingt eine Zeile je Test; die wertet
// test/test_custom_runner.py fuer "pio test" aus.
#include <vector>

#include <CppUTest/CommandLineTestRunner.h>

int main(int argc, char** argv) {
    std::vector<const char*> args(argv, argv + argc);
    args.push_back("-v");
    return CommandLineTestRunner::RunAllTests(static_cast<int>(args.size()), args.data());
}
