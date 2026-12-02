/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonHandler.hpp
 * @since     Jun 19, 2026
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
 * LEDSpicerUI::DaemonHandler
 *
 * Minimal link to the UI's test daemon. connect() launches it in the
 * foreground (-f), so the spawned PID is the daemon's and its log arrives on
 * pipes; disconnect() signals only that PID.
 * While connected, command() mimics the emitter and sends daemon messages as
 * UDP datagrams. Owned by TestSession.
 */
class DaemonHandler {

public:

	DaemonHandler()  = default;
	~DaemonHandler() = default;

	DaemonHandler(const DaemonHandler&)            = delete;
	DaemonHandler& operator=(const DaemonHandler&) = delete;

	/**
	 * Stops the previous test daemon and launches a new one; it is up once it
	 * logs that it is running. Any other daemon must be stopped already.
	 * @param configPath  test configuration to run (daemon -c).
	 * @param projectsDir isolated projects base (daemon -J).
	 * @param port        UDP port command() will address.
	 * @throws Message with the cause when the test daemon does not come up.
	 */
	void connect(const string& configPath, const string& projectsDir, const string& port);

	/**
	 * Stops the test daemon: SIGTERM, then SIGKILL if it outlives STOP_TIMEOUT_MS.
	 * @return false if it had to be killed.
	 */
	bool disconnect() noexcept;

	bool isConnected() const noexcept { return pid != 0; }

	/// Daemon command types. Values mirror the daemon's Message::Types enum.
	enum class Command : uint8_t {
		SetElement = 5, ClearElement = 6, SetGroup = 8, ClearGroup = 9
	};

	/**
	 * Sends a command (data fields, then flags and type) to the daemon.
	 * @return true if the datagram was sent.
	 */
	bool command(Command type, std::initializer_list<string> fields) noexcept;

	/// The test daemon ended on its own; carries the reason.
	sigc::signal<void(const string&)>& signalExited() noexcept { return exited; }

private:

	/// Budget, in ms, while waiting for the daemon to start or stop.
	static constexpr int
		START_TIMEOUT_MS = 5000,
		STOP_TIMEOUT_MS  = 5000;

	/// Logged by the daemon once its devices and socket are up.
	inline static const string READY_LINE {"LEDSpicer Running"};

	/// The test daemon's PID, 0 when none.
	Glib::Pid pid {0};

	Glib::RefPtr<Glib::IOChannel>
		out,
		err;

	sigc::connection
		childWatch,
		outWatch,
		errWatch;

	/// Datagram target, built at connect.
	Glib::RefPtr<Gio::Socket>             socket;
	Glib::RefPtr<Gio::InetSocketAddress> address;

	/// Last line the daemon wrote to stderr; its fatal error when it dies.
	string lastError;

	/// Exit reason, kept until the next launch.
	string exitReason;

	bool
		ready    = false,
		/// connect() or disconnect() is waiting: the exit is theirs to report.
		handling = false;

	sigc::signal<void(const string&)> exited;

	/**
	 * Reads the available lines from a daemon pipe.
	 * @return false once the pipe is closed.
	 */
	bool onOutput(Glib::IOCondition condition, bool isErr) noexcept;

	void onChildExit(Glib::Pid childPid, int status) noexcept;
};

} // namespace
