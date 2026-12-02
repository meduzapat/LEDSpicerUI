/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      MainWindow.hpp
 * @since     Feb 13, 2023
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

#include "config/ConfigFile.hpp"

#include "SortableListBox.hpp"
#include "DialogSettings.hpp"
#include "DialogProject.hpp"
#include "DialogPrompt.hpp"
#include "InputDirectoryNavigator.hpp"
#include "AnimationDirectoryNavigator.hpp"
#include "ProfileDirectoryNavigator.hpp"

#include "DataDialogs/DialogDevice.hpp"
#include "DataDialogs/DialogRestrictor.hpp"
#include "DataDialogs/DialogProcess.hpp"
#include "DataDialogs/DialogGroup.hpp"
#include "Layout/Layout.hpp"
#include "TestSession.hpp"
#include "StatusBar.hpp"

#pragma once

namespace LEDSpicerUI::Ui {

using LEDSpicerUI::Config::ConfigFile;

/**
 * LEDSpicerUI::MainWindow
 */
class MainWindow: public Gtk::ApplicationWindow {

public:

	// Configuration import flags.
	static constexpr int IMPORT_ALL = 15; // CONFIG | DEVICES | RESTRICTORS | MAPPINGS

	MainWindow(BaseObjectType* obj, Glib::RefPtr<Gtk::Builder> const &builder);

	virtual ~MainWindow();

protected:

	Gtk::Entry
		* inputUserId     = nullptr,
		* inputGroupId    = nullptr,
		* inputPortNumber = nullptr,
		* inputRunEvery   = nullptr;

	Gtk::ToggleButton* toggleCraftProfiles = nullptr;

	Gtk::SpinButton* inputFPS = nullptr;

	Gtk::ComboBoxText
		* comboUseColors = nullptr, /// colors.ini usage selector.
		* comboColors    = nullptr,
		* comboLogLevel  = nullptr;

	/// The list of data sources for ROM names.
	SortableListBox* listBoxDataSource = nullptr;

	/// Contains the possible pickers for colors when selecting colors randomly.
	Gtk::FlowBox* boxRandomColors = nullptr;

	/// Import configuration dialog.
	DialogImport dialogImportConfig;

	Gtk::Stack*  mainTabs       = nullptr;
	Gtk::Box*    mainTabsBox    = nullptr;
	Gtk::Button* btnImportConfig = nullptr;

	/// Daemon connection toggle (top bar).
	Gtk::ToggleButton* toggleConnect = nullptr;
	/// Guards reentrancy while mirroring the session state on toggleConnect.
	bool ignoreConnectToggle = false;

	/// Session state mirror; dropped before the window goes away.
	sigc::connection testStateConnection;

	/// Modal busy indicator (from glade); its label text is swapped per operation.
	Gtk::Window* busyWindow = nullptr;
	Gtk::Label*  busyLabel  = nullptr;

	/// @name Storage Collections
	Storage::BoxButtonCollection
		/// Created devices in the dialog devices.
		devices,
		/// Created restrictors in the dialog restrictors.
		restrictors,
		/// Created processes in the dialog processes.
		processes,
		/// Created groups in the dialog groups.
		groups;

	/// Navigator for input files.
	InputDirectoryNavigator inputNavigator;

	/// Navigator for animation files.
	AnimationDirectoryNavigator animationNavigator;

	/// Navigator for profile files.
	ProfileDirectoryNavigator profileNavigator;

	/// Visual board controller. Subscribed to Storage::Element lifecycle events.
	Layout::Layout layout;

	/**
	 * Populates the configuration.
	 * @param values if empty will use default values.
	 */
	void setConfiguration(const Values& values);

	/**
	 * @return the generated configuration.
	 */
	Values packLedspicerConfig() const noexcept;

	/**
	 * Starts or stops the test session from the toggle.
	 */
	void onConnectToggled();

	/**
	 * Mirrors the test session on the toggle, the layout and the busy window.
	 */
	void onTestStateChanged(TestSession::State state) noexcept;

	/**
	 * Shows/enables the connect toggle per mode (hidden/disabled/enabled).
	 */
	void updateDaemonControls() noexcept;

	/**
	 * Stales the staged test config when test-relevant data (devices, elements,
	 * groups, restrictors, port) changes, so it refreshes on the next test.
	 */
	void onDaemonConfigChanged() noexcept;

	/**
	 * Shows the modal busy spinner with text and paints it before blocking.
	 */
	void showBusy(const Glib::ustring& text) noexcept;

	/**
	 * Hides the modal busy spinner.
	 */
	void hideBusy() noexcept;

	/**
	 * Connects Dialogs with buttons.
	 * @param builder
	 */
	void prepareDialogs(Glib::RefPtr<Gtk::Builder> const &builder);

	/**
	 * Opens a project by name: sets current project, loads its config, and activates the UI.
	 * Persists the project to UI settings immediately if the config file already exists.
	 * @param name project directory name
	 * @param portable keep a new project's config inside its directory even
	 *        when the system config is available.
	 */
	void openProject(const string& name, bool portable = false);

	/**
	 * Applies the writability of both config sources to the UI: locks the
	 * affected tab pages and flags the data dialogs read-only. Runs after a
	 * project is opened and whenever the settings dialog closes.
	 */
	void applyWritability() noexcept;

	/**
	 * Reads a ledspicer.conf file.
	 * @param ledspicerconf
	 * @param wipe if true, will clean before importing.
	 * @return the conf data.
	 * @throws LEDSpicerUI::Message
	 */
	void readConfigFile(const string& ledspicerconf, bool wipe, uint8_t importFlags);

	/**
	 * Fill the colors combo box with available color profiles.
	 */
	void populateColorsCombo();
};

} // namespace
