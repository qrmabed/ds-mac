// korys kool konsoles: the DS app's own pieces (see common/DESIGN.md).
#pragma once
#include "KonsoleHome.h"
#include <atomic>
#include <functional>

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

// Controllers (common/DESIGN.md, "Controllers"). The emulator thread reports the pad it has open now (empty = none);
// the handler hears every change on the UI thread (a pad already plugged in at start included).
void PadChanged(const QString& name);
void OnPad(std::function<void(const QString& name, bool connected)> handler);
QString PadName();  // UI thread: the pad that is Player 1 now, or empty
// Test aid: KONSOLE_TEST_PAD=<seconds> plugs in a pretend pad 4 s after the app opens and pulls it out after that
// many seconds (a hot-plug check without a real controller).
void TestPad();
// Test aid: KONSOLE_TEST_MENUS=<seconds> prints the menu bar (every menu opened once) that many seconds after open,
// then clicks the items named in KONSOLE_TEST_TRIGGER ("Save State,Back to Home"), 2 s apart.
void TestMenus(class QMenuBar* bar);
}
