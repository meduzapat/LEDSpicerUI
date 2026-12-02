/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonLaunch.hpp
 * @since     Nov 30, 2026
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
 * LEDSpicerUI::DaemonLaunch
 *
 * Finds the paths the system passes to the daemon on its command line, since
 * -h only reports the compiled-in defaults. The systemd unit is checked first;
 * a running daemon covers any other launcher.
 */
class DaemonLaunch final {

public:

	/// Command line paths; empty when not passed.
	struct Paths {
		string
			configPath,
			projectsDir;
	};

	DaemonLaunch() = delete;

	/**
	 * Detects how binary is launched.
	 * @param binary selected daemon binary.
	 * @return empty paths when neither the unit nor a running daemon uses binary.
	 */
	static Paths detect(const string& binary);

	/**
	 * Reads -c/--config and -J/--projects-dir like the daemon does: an option
	 * consumes the next argument and the last occurrence wins.
	 * @param argv full command line, argv[0] included.
	 */
	static Paths parseArgs(const StringVector& argv);

	/**
	 * Extracts the first argv[]= list from `systemctl show -p ExecStart --value` output.
	 * @param output
	 * @return empty when there is no ExecStart.
	 */
	static StringVector parseExecStart(const string& output);

	/**
	 * @param argv0 a launcher's argv[0]; a bare name is resolved through PATH.
	 * @param binary
	 * @return true when both name the same file.
	 */
	static bool isBinary(const string& argv0, const string& binary);

	/// systemd unit installed by LEDSpicer.
	inline static const string DAEMON_UNIT {"ledspicerd.service"};

	/**
	 * @return the PIDs of every running daemon process.
	 */
	static StringVector runningPids();

	/**
	 * @param pid
	 * @return the process command line; empty when it exited or is a zombie.
	 */
	static StringVector commandLine(const string& pid);

protected:

	/**
	 * @return the unit's ExecStart command line, or empty without systemd or the unit.
	 */
	static StringVector systemdArgv();

	/**
	 * @return the command line of every running daemon process.
	 */
	static std::vector<StringVector> runningArgv();
};

} // namespace
