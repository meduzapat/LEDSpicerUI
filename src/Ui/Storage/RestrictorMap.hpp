/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      RestrictorMap.hpp
 * @since     Oct 14, 2023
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

#include "CollectionHandler.hpp"

#pragma once

namespace LEDSpicerUI::Ui::Storage {

/**
 * LEDSpicerUI::Ui::Storage::RestrictorMap
 */
class RestrictorMap: public Data {

public:

	using Data::Data;

	virtual ~RestrictorMap() = default;

	const string& getXmlTag()   const noexcept override { return TYPE_MAP; }
	const string& getCssClass() const noexcept override { return CSS_RESTRICTOR_MAP_BOX_BUTTON; }
	string createPrettyName()   const noexcept override;
	string createUniqueId()     const noexcept override;

	CollectionHandler* getCollectionHandler() const noexcept override { return CollectionHandler::getInstance(COLLECTION_RESTRICTOR_MAPS); }

protected:

	void addXmlAttributes(Values& attributes) const noexcept override;

};

} // namespace
