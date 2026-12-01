/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DaemonLaunchTest.cpp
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

#include <signal.h>
#include <sys/wait.h>
#include <gtest/gtest.h>
#include "DaemonLaunch.hpp"
#include "config/Settings.hpp"

using namespace LEDSpicerUI;
using namespace LEDSpicerUI::Constants;

TEST(DaemonLaunchTest, ParseArgsShortAndLong) {
	auto p {DaemonLaunch::parseArgs({"ledspicerd", "-c", "/a.conf", "-J", "/projects"})};
	EXPECT_EQ("/a.conf", p.configPath);
	EXPECT_EQ("/projects", p.projectsDir);

	p = DaemonLaunch::parseArgs({"ledspicerd", "--config", "/b.conf", "--projects-dir", "/other"});
	EXPECT_EQ("/b.conf", p.configPath);
	EXPECT_EQ("/other", p.projectsDir);
}

TEST(DaemonLaunchTest, ParseArgsNone) {
	const auto p {DaemonLaunch::parseArgs({"ledspicerd", "-f"})};
	EXPECT_TRUE(p.configPath.empty());
	EXPECT_TRUE(p.projectsDir.empty());
}

TEST(DaemonLaunchTest, ParseArgsLastWins) {
	const auto p {DaemonLaunch::parseArgs({"ledspicerd", "-c", "/a.conf", "--config", "/b.conf"})};
	EXPECT_EQ("/b.conf", p.configPath);
}

TEST(DaemonLaunchTest, ParseArgsValuesAreNotOptions) {
	// -j and -p consume "-c" as their value, so only the second -c counts.
	const auto p {DaemonLaunch::parseArgs({"ledspicerd", "-j", "-c", "-p", "-J", "-c", "/a.conf"})};
	EXPECT_EQ("/a.conf", p.configPath);
	EXPECT_TRUE(p.projectsDir.empty());
	// An option's value may look like an option.
	EXPECT_EQ("-J", DaemonLaunch::parseArgs({"ledspicerd", "-c", "-J"}).configPath);
}

TEST(DaemonLaunchTest, ParseArgsMissingValue) {
	EXPECT_TRUE(DaemonLaunch::parseArgs({"ledspicerd", "-c"}).configPath.empty());
}

TEST(DaemonLaunchTest, ParseExecStart) {
	const StringVector expected {"/usr/bin/ledspicerd", "-f", "-c", "/etc/arcade.conf"};
	EXPECT_EQ(expected, DaemonLaunch::parseExecStart(
		"{ path=/usr/bin/ledspicerd ; argv[]=/usr/bin/ledspicerd -f -c /etc/arcade.conf ; "
		"ignore_errors=no ; start_time=[n/a] ; stop_time=[n/a] ; pid=0 ; code=(null) ; status=0/0 }\n"
	));
	EXPECT_TRUE(DaemonLaunch::parseExecStart("").empty());
	EXPECT_TRUE(DaemonLaunch::parseExecStart("\n").empty());
}

TEST(DaemonLaunchTest, ParseExecStartFirstOnly) {
	const StringVector expected {"/usr/bin/ledspicerd"};
	EXPECT_EQ(expected, DaemonLaunch::parseExecStart(
		"{ path=/usr/bin/ledspicerd ; argv[]=/usr/bin/ledspicerd ; ignore_errors=no }\n"
		"{ path=/usr/bin/other ; argv[]=/usr/bin/other -c /x.conf ; ignore_errors=no }\n"
	));
}

TEST(DaemonLaunchTest, IsBinary) {
	const string
		dir    {string(PACKAGE_SAMPLES_DIR) + "daemon_launch"},
		binary {Glib::build_filename(dir, "ledspicerd")},
		link   {Glib::build_filename(dir, "link")},
		other  {Glib::build_filename(dir, "other")};
	std::filesystem::create_directory(dir);
	Glib::file_set_contents(binary, "");
	Glib::file_set_contents(other, "");
	std::filesystem::create_symlink(binary, link);

	EXPECT_TRUE(DaemonLaunch::isBinary(binary, binary));
	EXPECT_TRUE(DaemonLaunch::isBinary(link, binary));
	EXPECT_FALSE(DaemonLaunch::isBinary(other, binary));
	EXPECT_FALSE(DaemonLaunch::isBinary(Glib::build_filename(dir, "missing"), binary));
	EXPECT_FALSE(DaemonLaunch::isBinary("ledspicerd-not-in-path", binary));

	std::filesystem::remove_all(dir);
}

/**
 * Runs the dummy daemon so detect() finds a real process.
 */
class DaemonLaunchDetectTest : public ::testing::Test {

protected:

	Glib::Pid pid = 0;

	/**
	 * Starts the dummy with args and waits until /proc shows its command line.
	 * @param args
	 */
	void launch(const StringVector& args) {
		StringVector argv {DUMMY_DAEMON};
		argv.insert(argv.end(), args.begin(), args.end());
		Glib::spawn_async("", argv, Glib::SPAWN_DO_NOT_REAP_CHILD, Glib::SlotSpawnChildSetup(), &pid);
		// Until exec completes the child still shows the parent's command line.
		const string cmdline {"/proc/" + std::to_string(pid) + "/cmdline"};
		for (int i {0}; i < 100 and Glib::file_get_contents(cmdline).find(DUMMY_DAEMON) != 0; ++i)
			Glib::usleep(10000);
	}

	void TearDown() override {
		kill(pid, SIGTERM);
		waitpid(pid, nullptr, 0);
		Glib::spawn_close_pid(pid);
	}
};

TEST_F(DaemonLaunchDetectTest, Running) {
	launch({"-f", "-c", "/userdata/arcade.conf", "--projects-dir", "/userdata/projects/"});
	const auto p {DaemonLaunch::detect(DUMMY_DAEMON)};
	EXPECT_EQ("/userdata/arcade.conf", p.configPath);
	EXPECT_EQ("/userdata/projects/", p.projectsDir);
}

TEST_F(DaemonLaunchDetectTest, RunningOtherBinary) {
	launch({"-c", "/userdata/arcade.conf"});
	EXPECT_TRUE(DaemonLaunch::detect("/bin/sh").configPath.empty());
}

TEST_F(DaemonLaunchDetectTest, IgnoresSandboxDaemon) {
	const string sandboxDir {Glib::build_filename(Glib::get_tmp_dir(), TEST_SANDBOX_DIR)};
	launch({"-c", Glib::build_filename(sandboxDir, CONFIG_FILE), "-J", sandboxDir});
	const auto p {DaemonLaunch::detect(DUMMY_DAEMON)};
	EXPECT_TRUE(p.configPath.empty());
	EXPECT_TRUE(p.projectsDir.empty());
}
