/* The launcher's BuildRunner keeps what sbbuild prints after a step's FAILED line as the reason (issue #34: the
 * Building screen said only "The deps step failed; see build/logs.", and deps writes no log there).
 * Build & run (Linux/macOS), with <repo> a folder whose build/sbbuild fails a step:
 *   c++ -std=c++17 -Ilauncher/src tests/build_runner_test.cpp launcher/src/build_runner.cpp launcher/src/config.cpp \
 *     launcher/src/platform.cpp $(pkg-config --cflags --libs sdl3) -o /tmp/build_runner_test && /tmp/build_runner_test <repo> <step> <text> */
#include "build_runner.h"
#include <SDL3/SDL_timer.h>
#include <cstdio>

int main(int argc, char** argv)
{
	if (argc != 4)
		return 2;
	BuildRunner r;
	if (!r.start(argv[1], {"--only", "deps"}))
		return std::puts("FAIL: sbbuild did not start"), 1;
	while (r.running())
	{
		r.poll();
		SDL_Delay(10);
	}
	std::printf("exit=%d failed=%s\nreason=%s\n", r.exit_code, r.failed.c_str(), r.reason.c_str());
	const bool ok = r.exit_code && r.failed == argv[2] && r.reason.find(argv[3]) != std::string::npos;
	std::puts(ok ? "PASS" : "FAIL");
	return !ok;
}
