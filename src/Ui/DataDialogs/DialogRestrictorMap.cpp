/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 4; tab-width: 4 -*-  */
/**
 * @file      DialogRestrictorMap.cpp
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

#include "DialogRestrictorMap.hpp"

using namespace LEDSpicerUI::Ui::DataDialogs;

DialogRestrictorMap::DialogRestrictorMap(BaseObjectType* obj, const Glib::RefPtr<Gtk::Builder>& builder) noexcept :
	DialogForm(obj, builder)
{

	// Connect Restrictor Box and buttons.
	builder->get_widget_derived("BoxRestrictorMappings", box);
	builder->get_widget("BtnAddRestrictorMap",           btnAdd);
	setSignalAdd(btnAdd);
	setSignalApply();

	builder->get_widget("ComboboxRestrictorPlayer",    player);
	builder->get_widget("ComboboxRestrictorJoystick",  joystick);
	builder->get_widget("ComboboxRestrictorInterface", interface);

	// For checking.
	builder->get_widget("ComboBoxRestrictors", comboBoxRestrictors);

	// list of map ids to pick from.
	liststoreRestrictorMapId = static_cast<Gtk::ListStore*>(builder->get_object("liststoreRestrictorMapId").get());
}

void DialogRestrictorMap::load(DataMap& values) noexcept {
	createItems(values[Defaults::createCommonUniqueId({ownerData->createUniqueId(), COLLECTION_RESTRICTOR_MAPS})], values);
}

void DialogRestrictorMap::clearForm() noexcept {
	player->set_active(0);
	joystick->set_active(0);
	populateInterfacesCombobox();
	// Check if the hardware have interfaces left.
	if (Defaults::isMulti(comboBoxRestrictors->get_active_id()))
		interface->get_parent()->show();
	else
		interface->get_parent()->hide();
}

void DialogRestrictorMap::isValid() const {

	string newPlayer(createUniqueId());

	if (player->get_active_id() == "0") {
		throw Message("Invalid player number.");
	}
	if (joystick->get_active_id() == "0") {
		throw Message("Invalid joystick number.");
	}
	if (Defaults::isMulti(comboBoxRestrictors->get_active_id()) and interface->get_active_id().empty()) {
		throw Message("Missing hardware interface.");
	}
	if (action != Actions::EDIT or newPlayer != currentData->createUniqueId()) {
		if (currentData->getCollectionHandler()->isIdSet(newPlayer)) {
			throw Message("That player - joystick combination is already in use.");
		}
	}

	// A missing interface was healed: 1 on single-controller hardware, see retrieveData() otherwise.
	if (action == Actions::LOAD and not currentData->isSet(RESTRICTOR_INTERFACE)) {
		const string healed {Defaults::isMulti(comboBoxRestrictors->get_active_id()) ? interface->get_active_id() : "1"};
		Message::collect(
			"Restrictor map '" + currentData->createPrettyName() + "' in " + ownerData->createPrettyName()
			+ ": missing interface, set to " + healed
		);
	}
}

void DialogRestrictorMap::storeData() noexcept {

	currentData->setValue(PLAYER,   player->get_active_id());
	currentData->setValue(JOYSTICK, joystick->get_active_id());
	// The daemon requires the interface; single-controller hardware only has interface 1.
	currentData->setValue(
		RESTRICTOR_INTERFACE,
		Defaults::isMulti(comboBoxRestrictors->get_active_id()) ? interface->get_active_id() : "1"
	);
}

void DialogRestrictorMap::retrieveData() noexcept {
	player->set_active_id(currentData->getValue(PLAYER));
	joystick->set_active_id(currentData->getValue(JOYSTICK));
	const string name(comboBoxRestrictors->get_active_id());
	if (not Defaults::isMulti(name))
		return;
	if (currentData->isSet(RESTRICTOR_INTERFACE)) {
		interface->set_active_id(currentData->getValue(RESTRICTOR_INTERFACE));
		return;
	}
	// Missing interface: the player number is the usual wiring, otherwise the first free one.
	const uint8_t interfaces {Defaults::restrictorsInfo.at(name).interfaces};
	const string& playerId {currentData->getValue(PLAYER)};
	if (Defaults::isBetween(playerId, 1, interfaces) and not isInterfaceUsed(playerId))
		interface->set_active_id(playerId);
	else
		Defaults::selectFirstAvailableId(interface, interfaces, [this](const string& id) { return isInterfaceUsed(id); });
}

string DialogRestrictorMap::createUniqueId() const noexcept {
	return Defaults::createCommonUniqueId({player->get_active_id(), joystick->get_active_id()});
}

bool DialogRestrictorMap::checkAvailableInterfaces() const noexcept {
	// Unknown amount due to unknown restrictor.
	if (Defaults::restrictorsInfo.find(comboBoxRestrictors->get_active_id()) == Defaults::restrictorsInfo.end()) {
		return true;
	}
	// Allowed interfaces.
	auto total = Defaults::restrictorsInfo.at(comboBoxRestrictors->get_active_id()).interfaces;
	// Size of the map box.
	auto size = box->getSize();
	return size < total;
}

LEDSpicerUI::Ui::Storage::Data* DialogRestrictorMap::createData(Values& rawData) const noexcept {
	return new Storage::RestrictorMap(rawData);
}

void DialogRestrictorMap::populateInterfacesCombobox() noexcept {
	string name(comboBoxRestrictors->get_active_id());
	Defaults::populateComboBoxWithIds(
		liststoreRestrictorMapId,
		Defaults::restrictorsInfo.at(name).interfaces,
		[this](const string& id) { return isInterfaceUsed(id); },
		"Select Interface",
		"Interface #"
	);
	interface->set_active(0);
}

bool DialogRestrictorMap::isInterfaceUsed(const string& id) const noexcept {
	for (const auto& i : *items)
		if (i->getData()->getValue(RESTRICTOR_INTERFACE) == id)
			return true;
	return false;
}

void DialogRestrictorMap::trimToInterfaces(uint8_t maxInterfaces) noexcept {
	vector<Storage::BoxButton*> toRemove;
	for (auto btn : *items) {
		if (btn->getData()->isSet(RESTRICTOR_INTERFACE) and
			btn->getData()->getInt(RESTRICTOR_INTERFACE) > maxInterfaces)
			toRemove.push_back(btn);
	}
	string deleted;
	for (auto btn : toRemove) {
		deleted += btn->getData()->createPrettyName() + "\n";
		box->remove(*btn);
		items->remove(*btn);
	}
	if (not deleted.empty())
		Message::displayInfo(
			"Mappings removed (new restrictor has fewer interfaces):\n" + deleted,
			familyToDialog.at(COLLECTION_RESTRICTORS)
		);
}

void DialogRestrictorMap::afterCreate(Storage::BoxButton&) noexcept {
	// This is necessary to disable the add if needed.
	btnAdd->set_sensitive(checkAvailableInterfaces());
	if (onMapsChanged) onMapsChanged();
}

void DialogRestrictorMap::afterDeleteConfirmation(Storage::BoxButton& boxButton) noexcept {
	DialogForm::afterDeleteConfirmation(boxButton);
	// Deleting a map frees an interface, so adding is possible again.
	btnAdd->set_sensitive(true);
	if (onMapsChanged) onMapsChanged();
}
