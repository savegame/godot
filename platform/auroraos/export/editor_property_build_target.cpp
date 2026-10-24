/**************************************************************************/
/*  editor_property_build_target.cpp                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/


#include "editor_property_build_target.h"

#include "core/object/callable_mp.h"
#include "core/os/os.h"
#include "editor/settings/editor_settings.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/option_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/scene_string_names.h"

void EditorPropertyAuroraOSBuildTarget::_thread_func(void *p_userdata) {
	EditorPropertyAuroraOSBuildTarget *self = static_cast<EditorPropertyAuroraOSBuildTarget *>(p_userdata);

	// sfdk refuses to run outside the SDK workspace, the home directory by default.
	List<String> args = { "-C", OS::get_singleton()->get_environment("HOME"), "engine", "exec", "sb2-config", "-l" };
	String output;
	int exit_code = -1;
	Error err = OS::get_singleton()->execute(self->sfdk, args, &output, &exit_code);

	PackedStringArray found;
	if (err == OK && exit_code == 0) {
		// Targets are listed per architecture, e.g. AuroraOS-5.1.3.85-MB2-aarch64,
		// along with their .default snapshots.
		for (const String &line : output.split("\n", false)) {
			String target = line.strip_edges();
			if (target.contains(".default") || target.contains(" ")) {
				continue;
			}
			for (const char *arch : { "-aarch64", "-armv7hl", "-x86_64" }) {
				if (target.ends_with(arch)) {
					target = target.trim_suffix(arch);
					if (!found.has(target)) {
						found.push_back(target);
					}
					break;
				}
			}
		}
		found.sort();
	}

	self->targets = found;
	callable_mp(self, &EditorPropertyAuroraOSBuildTarget::_targets_received).call_deferred();
}

void EditorPropertyAuroraOSBuildTarget::_refresh() {
	if (thread.is_started()) {
		return;
	}
	sfdk = EDITOR_GET("export/auroraos/sfdk");
	refresh_button->set_disabled(true);
	options->set_tooltip_text(TTR("Getting build targets from the AuroraOS SDK..."));
	thread.start(_thread_func, this);
}

void EditorPropertyAuroraOSBuildTarget::_targets_received() {
	thread.wait_to_finish();
	loaded = true;
	refresh_button->set_disabled(false);
	options->set_tooltip_text(targets.is_empty() ? TTR("No build targets found, check the sfdk path and that the SDK build engine is running.") : String());
	_update_options();
	if (options->get_popup()->is_visible()) {
		options->show_popup();
	}
}

void EditorPropertyAuroraOSBuildTarget::_about_to_popup() {
	if (!loaded) {
		_refresh();
	}
}

void EditorPropertyAuroraOSBuildTarget::_option_selected(int p_index) {
	emit_changed(get_edited_property(), options->get_item_text(p_index));
}

void EditorPropertyAuroraOSBuildTarget::_update_options() {
	String current = get_edited_property_value();
	PackedStringArray items = targets;
	if (!current.is_empty() && !items.has(current)) {
		items.insert(0, current);
	}

	options->clear();
	for (const String &item : items) {
		options->add_item(item);
	}
	options->select(items.find(current));
}

void EditorPropertyAuroraOSBuildTarget::_notification(int p_what) {
	if (p_what == NOTIFICATION_THEME_CHANGED) {
		refresh_button->set_button_icon(get_editor_theme_icon(SNAME("Reload")));
	}
}

void EditorPropertyAuroraOSBuildTarget::update_property() {
	_update_options();
}

EditorPropertyAuroraOSBuildTarget::EditorPropertyAuroraOSBuildTarget() {
	HBoxContainer *hbox = memnew(HBoxContainer);
	add_child(hbox);

	options = memnew(OptionButton);
	options->set_h_size_flags(SIZE_EXPAND_FILL);
	options->set_clip_text(true);
	options->get_popup()->connect("about_to_popup", callable_mp(this, &EditorPropertyAuroraOSBuildTarget::_about_to_popup));
	options->connect(SceneStringName(item_selected), callable_mp(this, &EditorPropertyAuroraOSBuildTarget::_option_selected));
	hbox->add_child(options);
	add_focusable(options);

	refresh_button = memnew(Button);
	refresh_button->set_tooltip_text(TTR("Get build targets from the AuroraOS SDK"));
	refresh_button->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyAuroraOSBuildTarget::_refresh));
	hbox->add_child(refresh_button);
}

EditorPropertyAuroraOSBuildTarget::~EditorPropertyAuroraOSBuildTarget() {
	if (thread.is_started()) {
		thread.wait_to_finish();
	}
}

// The Editor Settings dialog edits a SectionedInspectorFilter, the search edits EditorSettings.
bool EditorInspectorPluginAuroraOS::can_handle(Object *p_object) {
	// Editors of array and dictionary elements ask plugins without an object.
	return p_object && (Object::cast_to<EditorSettings>(p_object) || p_object->is_class("SectionedInspectorFilter"));
}

bool EditorInspectorPluginAuroraOS::parse_property(Object *p_object, const Variant::Type p_type, const String &p_path, const PropertyHint p_hint, const String &p_hint_text, const BitField<PropertyUsageFlags> p_usage, const bool p_wide) {
	if (p_type == Variant::STRING && p_hint == PROPERTY_HINT_PLACEHOLDER_TEXT && p_hint_text == AURORAOS_BUILD_TARGET_HINT && p_path.ends_with("build_target")) {
		add_property_editor(p_path, memnew(EditorPropertyAuroraOSBuildTarget));
		return true;
	}
	return false;
}
