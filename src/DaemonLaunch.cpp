/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonLaunch.cpp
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

#include "DaemonLaunch.hpp"
#include "DaemonSandbox.hpp"
#include "config/Settings.hpp"

using namespace LEDSpicerUI;
using namespace LEDSpicerUI::Constants;

DaemonLaunch::Paths DaemonLaunch::detect(const string& binary) {

	if (const auto argv {systemdArgv()}; not argv.empty() and isBinary(argv.front(), binary))
		return parseArgs(argv);

	// The UI's test daemon runs from the sandbox and says nothing about the system launch.
	const string sandboxConfig {Glib::build_filename(DaemonSandbox::getDir(), CONFIG_FILE)};
	for (const auto& argv : runningArgv()) {
		if (not isBinary(argv.front(), binary))
			continue;
		const auto paths {parseArgs(argv)};
		if (paths.configPath != sandboxConfig)
			return paths;
	}
	return {};
}

DaemonLaunch::Paths DaemonLaunch::parseArgs(const StringVector& argv) {
	Paths paths;
	for (size_t i {1}; i + 1 < argv.size(); ++i) {
		const string& option {argv[i]};
		if (option == "-c" or option == "--config")
			paths.configPath = argv[++i];
		else if (option == "-J" or option == "--projects-dir")
			paths.projectsDir = argv[++i];
		// Their values must not be read as options.
		else if (option == "-j" or option == "--project" or option == "-p" or option == "--profile")
			++i;
	}
	return paths;
}

StringVector DaemonLaunch::parseExecStart(const string& output) {
	const string marker {"argv[]="};
	const auto start {output.find(marker)};
	if (start == string::npos)
		return {};
	const auto begin {start + marker.size()};
	// systemd prints the arguments space separated and unquoted.
	std::istringstream args(output.substr(begin, output.find(" ;", begin) - begin));
	StringVector argv;
	for (string arg; args >> arg;)
		argv.push_back(arg);
	return argv;
}

bool DaemonLaunch::isBinary(const string& argv0, const string& binary) {
	std::error_code ec;
	return std::filesystem::equivalent(
		Glib::path_is_absolute(argv0) ? argv0 : Glib::find_program_in_path(argv0),
		binary,
		ec
	);
}

StringVector DaemonLaunch::systemdArgv() {
	string output;
	if (not Defaults::runCommand("systemctl show " + DAEMON_UNIT + " -p ExecStart --value", output))
		return {};
	return parseExecStart(output);
}

std::vector<StringVector> DaemonLaunch::runningArgv() {
	std::vector<StringVector> result;
	for (const auto& pid : runningPids())
		if (auto argv {commandLine(pid)}; not argv.empty())
			result.push_back(std::move(argv));
	return result;
}

StringVector DaemonLaunch::runningPids() {
	string output;
	if (not Defaults::runCommand("pidof " + DAEMON_BINARY, output))
		return {};
	std::istringstream pidList(output);
	StringVector pids;
	for (string pid; pidList >> pid;)
		pids.push_back(pid);
	return pids;
}

StringVector DaemonLaunch::commandLine(const string& pid) {
	string cmdline;
	try {
		cmdline = Glib::file_get_contents("/proc/" + pid + "/cmdline");
	}
	// Exited since it was listed.
	catch (const Glib::FileError&) {
		return {};
	}
	// NUL separated; a zombie has none.
	std::istringstream args(cmdline);
	StringVector argv;
	for (string arg; std::getline(args, arg, '\0');)
		argv.push_back(arg);
	return argv;
}
