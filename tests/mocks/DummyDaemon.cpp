/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DummyDaemon.cpp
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

#include <iostream>
#include <string>
#include <unistd.h>

/**
 * Stand-in for ledspicerd: answers -v and -h like the daemon, otherwise idles
 * until killed so its command line can be inspected through /proc.
 */
int main(int argc, char* argv[]) {
	const std::string option {argc > 1 ? argv[1] : ""};
	if (option == "-v") {
		std::cout << PACKAGE_DATA_NAME " " MINIMUM_COMPATIBILITY << std::endl;
		return 0;
	}
	if (option == "-h") {
		std::cout <<
			"Data dir:     /usr/share/ledspicer/\n"
			"Projects dir: /home/dummy/.local/share/ledspicer/projects/\n"
			"If -c or --config is not provided LEDSpicer will use /etc/ledspicer.conf"
			<< std::endl;
		return 0;
	}
	pause();
	return 0;
}
