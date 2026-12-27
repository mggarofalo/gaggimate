// Simulator console: with `--console`, the simulator reads one command a line from standard input and answers each
// with one line starting "sim> ". It lets a script reach what only the touch screen can do (taps, the pairing panel's
// controls) and take screenshots along the way. See sim/README.md for the commands.
#pragma once

void simConsoleEnable();
void simConsolePoll(); // once per turn of the main loop
