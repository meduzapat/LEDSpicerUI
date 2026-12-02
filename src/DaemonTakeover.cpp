/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonTakeover.cpp
 * @since     Dec 1, 2026
 * @author    Patricio A. Rossi (MeduZa)
 *
 * @copyright Copyright © 2018 - 2027 Patricio A. Rossi (MeduZa)
 *
 * @copyright LEDSpicerUI is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * @copyright LEDSpicerUI is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * @copyright You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "DaemonTakeover.hpp"
#include "DaemonLaunch.hpp"
#include "Ui/Message.hpp"

using namespace LEDSpicerUI;
using namespace LEDSpicerUI::Constants;
using LEDSpicerUI::Ui::Message;

bool DaemonTakeover::isDaemonRunning() {
	return serviceState() == "active" or not DaemonLaunch::runningPids().empty();
}

bool DaemonTakeover::stop() {

	const string state {serviceState()};
	if (state == "active") {
		systemctl("stop");
		serviceStopped = true;
	}
	// Stopped outside the UI and still shutting down: systemd finishes it, nothing to restore.
	else if (state == "deactivating" and not Defaults::waitUntil(
		[] { return serviceState() != "deactivating"; },
		SERVICE_STOP_TIMEOUT_MS
	)) {
		throw Message(DaemonLaunch::DAEMON_UNIT + " is still stopping; try again when it is done");
	}

	const auto pids {DaemonLaunch::runningPids()};
	if (pids.empty())
		return true;

	for (const auto& pid : pids) {
		auto argv {DaemonLaunch::commandLine(pid)};
		argv.erase(std::remove_if(argv.begin(), argv.end(), [](const string& arg) {
			return arg == "-f" or arg == "--foreground";
		}), argv.end());
		if (kill(std::stoi(pid), SIGTERM) != 0)
			throw Message("Cannot stop " + DAEMON_BINARY + " (PID " + pid + "): " + Glib::strerror(errno));
		commandLines.push_back(std::move(argv));
	}
	const auto stopped {[] { return DaemonLaunch::runningPids().empty(); }};
	const bool graceful {Defaults::waitUntil(stopped, STOP_TIMEOUT_MS)};
	if (not graceful) {
		for (const auto& pid : DaemonLaunch::runningPids())
			kill(std::stoi(pid), SIGKILL);
		if (not Defaults::waitUntil(stopped, STOP_TIMEOUT_MS))
			throw Message("The running " + DAEMON_BINARY + " did not stop, even with SIGKILL");
	}
	if (Defaults::waitUntil([] { return not DaemonLaunch::runningPids().empty(); }, RESPAWN_WINDOW_MS)) {
		// The supervisor owns the daemon again; relaunching it would run a second one.
		commandLines.clear();
		throw Message(DAEMON_BINARY + " was restarted by its supervisor; stop it manually to test");
	}
	return graceful;
}

void DaemonTakeover::restore() {
	StringVector failures;
	if (serviceStopped) {
		serviceStopped = false;
		try {
			systemctl("start");
		}
		catch (Message& e) {
			failures.push_back(e.takeMessage());
		}
	}
	for (const auto& argv : commandLines) {
		try {
			// Without -f the daemon detaches by itself.
			Glib::spawn_async("", std::vector<std::string>(argv.begin(), argv.end()), Glib::SPAWN_SEARCH_PATH);
		}
		catch (const Glib::Error& e) {
			failures.push_back("Cannot relaunch " + DAEMON_BINARY + ": " + string(e.what()));
		}
	}
	commandLines.clear();
	if (not failures.empty())
		throw Message(Defaults::implode(failures, '\n'));
}

string DaemonTakeover::serviceState() {
	// Non-zero for anything but active; the state is printed regardless, and nothing without systemd.
	string state;
	Defaults::runCommand("systemctl is-active " + DaemonLaunch::DAEMON_UNIT, state);
	Defaults::trim(state);
	return state;
}

void DaemonTakeover::systemctl(const string& verb) {
	string output;
	if (Defaults::runCommandAsync({"systemctl", verb, DaemonLaunch::DAEMON_UNIT}, output))
		return;
	Defaults::trim(output);
	// polkit refused: the installed rule authorizes members of the daemon manager group.
	if (output.find("Access denied") != string::npos)
		output += "\nTo allow it, run: sudo usermod -aG " DAEMON_MANAGER_GROUP " $USER, then log in again.";
	throw Message("systemctl " + verb + ' ' + DaemonLaunch::DAEMON_UNIT + " failed: " + output);
}
