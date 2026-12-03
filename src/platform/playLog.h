#pragma once

// The play log: what happened while playing (levels, cameras, sequences...),
// in UserData\play.log, so a player can send it with a report. One log a run;
// the run before stays in UserData\play.prev.log

#include <string>

// Starts this run's log (the last one becomes play.prev.log), with the date
void playLogStart();
// Adds a line (written at once: nothing is lost if the program stops)
void playLogLine(const std::string& line);
