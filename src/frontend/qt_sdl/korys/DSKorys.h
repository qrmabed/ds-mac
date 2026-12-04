// korys kool konsoles: the DS app's own pieces (see common/DESIGN.md).
#pragma once
#include "KonsoleHome.h"
#include <atomic>

namespace Korys
{
// Reads a DS game file: name and code from its header, the icon from its banner.
Konsole::GameInfo ReadNDS(const QString& path);

// The game running now (for the window title and the play log).
void SetTitle(const QString& name);
QString Title();

// Game frames per second, measured by the emulator thread.
extern std::atomic<double> FPS;

// "scale=3x renderer=GL jit=1 ...": the settings that matter for speed, for the play log.
QString Summary();
}
