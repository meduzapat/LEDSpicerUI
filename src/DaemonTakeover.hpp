/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonTakeover.hpp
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

#include "Defaults.hpp"

#pragma once

namespace LEDSpicerUI {

/**
 * LEDSpicerUI::DaemonTakeover
 *
 * Frees the hardware from the system's daemon for testing and brings it back
 * afterwards, matching how it was launched: a running ledspicerd.service is
 * stopped and started through systemctl (polkit may ask for a password); any
 * other daemon gets SIGTERM and is relaunched from its command line.
 * A supervisor that respawns a terminated daemon is reported, not fought.
 */
class DaemonTakeover final {

public:

	/**
	 * @return true when a daemon is running (service or process).
	 */
	static bool isDaemonRunning();

	/**
	 * Stops the running daemon and records how to restore it. A unit already
	 * stopping is left to systemd; a process ignoring SIGTERM gets SIGKILL.
	 * @return false if a process had to be killed.
	 * @throws Message when it cannot be stopped or comes back by itself.
	 */
	bool stop();

	/**
	 * Brings back what stop() stopped; a no-op when nothing was.
	 * @throws Message when it cannot be restarted.
	 */
	void restore();

private:

	/// Budgets, in ms: a terminated daemon to exit, a stopping unit to finish, and the window watched for a respawn.
	static constexpr int
		STOP_TIMEOUT_MS         = 5000,
		SERVICE_STOP_TIMEOUT_MS = 30000,
		RESPAWN_WINDOW_MS       = 2000;

	/// The service was stopped by stop().
	bool serviceStopped = false;

	/// Command lines of the terminated processes, without -f so they detach again.
	std::vector<StringVector> commandLines;

	/**
	 * @return the unit's state as systemctl prints it (active, deactivating, failed, …); empty without systemd.
	 */
	static string serviceState();

	/**
	 * Runs systemctl on the daemon unit.
	 * @throws Message with systemctl's output on failure.
	 */
	static void systemctl(const string& verb);
};

} // namespace
