/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonHandler.cpp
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

#include "DaemonHandler.hpp"
#include "config/Settings.hpp"
#include "Ui/Message.hpp"
#include <sys/wait.h>

using namespace LEDSpicerUI;
using namespace LEDSpicerUI::Constants;
using LEDSpicerUI::Config::Settings;
using LEDSpicerUI::Ui::Message;

void DaemonHandler::connect(const string& configPath, const string& projectsDir, const string& port) {

	disconnect();

	const int portNumber {std::atoi(port.c_str())};
	if (portNumber <= 0 or portNumber > 65535)
		throw Message("Invalid port " + port);

	int outFd, errFd;
	try {
		Glib::spawn_async_with_pipes(
			"",
			std::vector<std::string>{Settings::get().getBinaryPath(), "-c", configPath, "-J", projectsDir, "-f"},
			Glib::SPAWN_SEARCH_PATH | Glib::SPAWN_DO_NOT_REAP_CHILD,
			Glib::SlotSpawnChildSetup(),
			&pid,
			nullptr,
			&outFd,
			&errFd
		);
	}
	catch (const Glib::Error& e) {
		throw Message("Cannot launch the daemon: " + string(e.what()));
	}

	ready = false;
	lastError.clear();
	exitReason.clear();
	childWatch = Glib::signal_child_watch().connect(sigc::mem_fun(*this, &DaemonHandler::onChildExit), pid);
	out = Glib::IOChannel::create_from_fd(outFd);
	err = Glib::IOChannel::create_from_fd(errFd);
	for (auto& channel : {out, err}) {
		channel->set_close_on_unref(true);
		channel->set_flags(Glib::IO_FLAG_NONBLOCK);
	}
	outWatch = Glib::signal_io().connect(
		[this](Glib::IOCondition condition) { return onOutput(condition, false); },
		out,
		Glib::IO_IN | Glib::IO_HUP
	);
	errWatch = Glib::signal_io().connect(
		[this](Glib::IOCondition condition) { return onOutput(condition, true); },
		err,
		Glib::IO_IN | Glib::IO_HUP
	);

	handling = true;
	const bool up {Defaults::waitUntil([this] { return ready or not pid; }, START_TIMEOUT_MS)};
	handling = false;
	if (not pid)
		throw Message("The daemon exited: " + exitReason);
	if (not up) {
		disconnect();
		throw Message("The daemon did not report running within " + std::to_string(START_TIMEOUT_MS / 1000) + " s");
	}

	socket  = Gio::Socket::create(Gio::SOCKET_FAMILY_IPV4, Gio::SOCKET_TYPE_DATAGRAM, Gio::SOCKET_PROTOCOL_UDP);
	address = Gio::InetSocketAddress::create(
		Gio::InetAddress::create_loopback(Gio::SOCKET_FAMILY_IPV4),
		static_cast<uint16_t>(portNumber)
	);
}

bool DaemonHandler::disconnect() noexcept {
	socket.reset();
	address.reset();
	if (not pid)
		return true;
	handling = true;
	kill(pid, SIGTERM);
	const bool graceful {Defaults::waitUntil([this] { return not pid; }, STOP_TIMEOUT_MS)};
	if (not graceful) {
		kill(pid, SIGKILL);
		Defaults::waitUntil([this] { return not pid; }, STOP_TIMEOUT_MS);
	}
	handling = false;
	return graceful;
}

bool DaemonHandler::onOutput(Glib::IOCondition condition, bool isErr) noexcept {
	auto& channel {isErr ? err : out};
	Glib::ustring line;
	try {
		while (channel->read_line(line) == Glib::IO_STATUS_NORMAL) {
			string text {line.raw()};
			Defaults::trim(text);
			if (isErr and not text.empty())
				lastError = text;
			else if (text == READY_LINE)
				ready = true;
		}
	}
	catch (const Glib::Error&) {
		return false;
	}
	return not (condition & Glib::IO_HUP);
}

void DaemonHandler::onChildExit(Glib::Pid childPid, int status) noexcept {
	Glib::spawn_close_pid(childPid);
	pid = 0;
	// Collect what the daemon wrote before it died.
	onOutput(Glib::IO_IN, false);
	onOutput(Glib::IO_IN, true);
	outWatch.disconnect();
	errWatch.disconnect();
	out.reset();
	err.reset();
	socket.reset();
	address.reset();

	if (not lastError.empty())
		exitReason = lastError;
	else if (WIFSIGNALED(status))
		exitReason = "killed by signal " + std::to_string(WTERMSIG(status));
	else
		exitReason = "exit code " + std::to_string(WEXITSTATUS(status));

	if (not handling)
		exited.emit(exitReason);
}

bool DaemonHandler::command(Command type, std::initializer_list<string> fields) noexcept {
	if (not socket)
		return false;

	// Wire format mirrors the daemon's Message::toString(): data fields, then
	// flags, then type, each terminated by RECORD_SEPARATOR.
	std::stringstream ss;
	for (const auto& field : fields)
		ss << field << RECORD_SEPARATOR;
	ss << 0 << RECORD_SEPARATOR << static_cast<int>(type) << RECORD_SEPARATOR;
	const string payload {ss.str()};

	try {
		socket->send_to(address, payload.data(), payload.size());
	}
	catch (const Glib::Error&) {
		return false;
	}
	return true;
}
