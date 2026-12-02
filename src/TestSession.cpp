/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      TestSession.cpp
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

#include "TestSession.hpp"
#include "Ui/Message.hpp"
#include "Ui/StatusBar.hpp"
#include "config/Settings.hpp"

using namespace LEDSpicerUI;
using namespace LEDSpicerUI::Constants;
using LEDSpicerUI::Config::Settings;
using LEDSpicerUI::Ui::StatusBar;
using LEDSpicerUI::Ui::Storage::BoxButtonCollection;

TestSession TestSession::instance;

void TestSession::initialize(
	std::function<Values()> settings,
	const BoxButtonCollection& devices,
	const BoxButtonCollection& restrictors,
	const BoxButtonCollection& groups
) noexcept {
	this->settings    = std::move(settings);
	this->devices     = &devices;
	this->restrictors = &restrictors;
	this->groups      = &groups;
	daemon.signalExited().connect([this](const string& reason) {
		stale = false;
		setState(State::Off);
		StatusBar::getInstance().push("The test daemon stopped: " + reason, StatusBar::Severity::Error);
	});
}

void TestSession::setAvailable(bool available) noexcept {
	if (available == isAvailable())
		return;
	if (available) {
		try {
			sandbox = std::make_unique<DaemonSandbox>();
		}
		catch (Message& e) {
			StatusBar::getInstance().push(
				"Could not prepare the test sandbox: " + e.takeMessage(),
				StatusBar::Severity::Warning
			);
		}
		return;
	}
	stop();
	sandbox.reset();
}

bool TestSession::start() noexcept {
	if (not takeoverAllowed and DaemonTakeover::isDaemonRunning()) {
		if (Message::ask(
			"A LEDSpicer daemon is running and holds the hardware.\n"
			"Stop it while testing? It is restarted when test mode ends."
		) != Gtk::RESPONSE_YES) {
			setState(State::Off);
			return false;
		}
		takeoverAllowed = true;
	}
	setState(State::Starting);
	string error;
	try {
		if (not takeover.stop())
			StatusBar::getInstance().push(
				"The running daemon ignored SIGTERM and was killed",
				StatusBar::Severity::Warning
			);
		setState(launch(error) ? State::Live : State::Off);
	}
	catch (Message& e) {
		error = e.takeMessage();
		setState(State::Off);
	}
	if (state == State::Off) {
		StatusBar::getInstance().push("Cannot connect: " + error, StatusBar::Severity::Error);
		return false;
	}
	stale = false;
	StatusBar::getInstance().push("Daemon connected", StatusBar::Severity::Success);
	return true;
}

bool TestSession::stop() noexcept {
	if (state == State::Off)
		return true;
	setState(State::Stopping);
	const bool stopped {daemon.disconnect()};
	stale = false;
	setState(State::Off);
	if (stopped)
		StatusBar::getInstance().push("Test mode off", StatusBar::Severity::Info);
	else
		StatusBar::getInstance().push(
			"Test mode off: the test daemon ignored SIGTERM and was killed",
			StatusBar::Severity::Warning
		);
	return stopped;
}

void TestSession::markStale() noexcept {
	if (state != State::Live or stale)
		return;
	stale = true;
	StatusBar::getInstance().push(
		"Base configuration changed — it will refresh on your next test.",
		StatusBar::Severity::Info
	);
}

bool TestSession::send(DaemonHandler::Command type, std::initializer_list<string> fields) noexcept {
	if (state != State::Live)
		return false;
	if (stale) {
		refresh();
		return false;
	}
	return daemon.command(type, fields);
}

bool TestSession::runRotator(const StringVector& positional, string& output) noexcept {
	// A live daemon's config is shared; otherwise stage a fresh one for this test.
	if (state == State::Live) {
		if (stale) {
			refresh();
			return false;
		}
	}
	else {
		try {
			stage();
		}
		catch (Message& e) {
			output = e.takeMessage();
			return false;
		}
	}
	const string rotator {
		(std::filesystem::path(Settings::get().getBinaryPath()).parent_path() / ROTATOR_BINARY).string()
	};
	if (not std::filesystem::exists(rotator)) {
		output = "Rotator binary not found next to the daemon.";
		return false;
	}
	return Defaults::runCommand(
		Glib::shell_quote(rotator) + " -c " + Glib::shell_quote(sandbox->getConfigPath())
			+ " " + Defaults::implode(positional, ' '),
		output
	);
}

void TestSession::setState(State newState) noexcept {
	state = newState;
	// Every way out of a session gives the hardware back to the system's daemon.
	if (state == State::Off) {
		try {
			takeover.restore();
		}
		catch (Message& e) {
			StatusBar::getInstance().push(
				"Could not restart the LEDSpicer daemon: " + e.takeMessage(),
				StatusBar::Severity::Warning
			);
		}
	}
	stateChanged.emit(state);
}

string TestSession::stage() {
	Values values {settings()};
	const string port {values.getValue("port")};
	sandbox->regenerate(std::move(values), *devices, *restrictors, *groups);
	return port;
}

bool TestSession::launch(string& error) noexcept {
	// The test daemon reads its config from the sandbox; stop it before the files are rewritten.
	daemon.disconnect();
	try {
		const string port {stage()};
		daemon.connect(sandbox->getConfigPath(), sandbox->getProjectsDir(), port);
		return true;
	}
	catch (Message& e) {
		error = e.takeMessage();
		return false;
	}
}

void TestSession::refresh() noexcept {
	setState(State::Starting);
	string error;
	setState(launch(error) ? State::Live : State::Off);
	if (state == State::Off) {
		StatusBar::getInstance().push("Daemon refresh failed: " + error, StatusBar::Severity::Warning);
		return;
	}
	stale = false;
}
