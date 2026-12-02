/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      TestSession.hpp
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

#include "DaemonHandler.hpp"
#include "DaemonSandbox.hpp"
#include "DaemonTakeover.hpp"

#pragma once

namespace LEDSpicerUI {

/**
 * LEDSpicerUI::TestSession
 *
 * Owns live testing: the sandbox, the test daemon and whether the staged config
 * still matches the live data. Every transition is announced through
 * signalStateChanged(), so the UI mirrors the state instead of holding it.
 */
class TestSession {

public:

	enum class State : uint8_t { Off, Starting, Live, Stopping };

	static TestSession& getInstance() noexcept { return instance; }

	TestSession(const TestSession&)            = delete;
	TestSession& operator=(const TestSession&) = delete;

	/**
	 * Binds the live data the sandbox config is built from.
	 * @param settings    packs the root values (the port is read from them).
	 * @param devices
	 * @param restrictors
	 * @param groups
	 */
	void initialize(
		std::function<Values()> settings,
		const Ui::Storage::BoxButtonCollection& devices,
		const Ui::Storage::BoxButtonCollection& restrictors,
		const Ui::Storage::BoxButtonCollection& groups
	) noexcept;

	/**
	 * Creates or drops the sandbox; dropping it stops a running session first.
	 * @param available true in interactive mode.
	 */
	void setAvailable(bool available) noexcept;

	bool isAvailable() const noexcept { return static_cast<bool>(sandbox); }

	/**
	 * Stops the system's daemon (asking once per run of the UI), then stages
	 * the config and launches the test daemon.
	 * @return true when Live; failures are reported and end Off.
	 */
	bool start() noexcept;

	/**
	 * Stops the test daemon and ends the session; a no-op when Off.
	 * @return false if the test daemon had to be killed.
	 */
	bool stop() noexcept;

	/**
	 * The live data drifted from the staged config: the next test refreshes it.
	 */
	void markStale() noexcept;

	/**
	 * Sends a command to the test daemon. A stale session refreshes instead and
	 * drops this command; the user repeats the test against the fresh daemon.
	 * @return true if the command was sent.
	 */
	bool send(DaemonHandler::Command type, std::initializer_list<string> fields) noexcept;

	/**
	 * Runs the rotator; needs no daemon. While Live it shares the daemon's config
	 * under the same stale rule as send(), otherwise it stages a fresh one.
	 * @param positional flat token list passed after `rotator -c <conf>`.
	 * @param output     captured rotator output (stdout with stderr appended).
	 * @return true if the rotator ran and exited cleanly.
	 */
	bool runRotator(const StringVector& positional, string& output) noexcept;

	State getState() const noexcept { return state; }

	sigc::signal<void(State)>& signalStateChanged() noexcept { return stateChanged; }

private:

	TestSession()  = default;
	~TestSession() = default;

	static TestSession instance;

	/// Root values provider, bound by initialize().
	std::function<Values()> settings;

	const Ui::Storage::BoxButtonCollection
		* devices     = nullptr,
		* restrictors = nullptr,
		* groups      = nullptr;

	/// Exists only while available.
	std::unique_ptr<DaemonSandbox> sandbox;

	DaemonHandler daemon;

	/// Frees the hardware from the system's daemon; restored whenever the session ends.
	DaemonTakeover takeover;

	/// The user agreed to stop the system's daemon while testing.
	bool takeoverAllowed {false};

	State state {State::Off};

	/// The staged config no longer matches the live data.
	bool stale {false};

	sigc::signal<void(State)> stateChanged;

	void setState(State newState) noexcept;

	/**
	 * Writes the sandbox config from the live data.
	 * @return the port it sets.
	 * @throws Message if the config cannot be written.
	 */
	string stage();

	/**
	 * Stages the config and (re)launches the test daemon.
	 * @param error set to the cause on failure.
	 * @return true once the test daemon is up.
	 */
	bool launch(string& error) noexcept;

	/**
	 * Redeploys a stale session in place.
	 */
	void refresh() noexcept;
};

} // namespace
