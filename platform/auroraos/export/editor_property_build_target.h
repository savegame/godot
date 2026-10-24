/**************************************************************************/
/*  editor_property_build_target.h                                        */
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


#pragma once

#include "core/os/thread.h"
#include "editor/inspector/editor_inspector.h"

class Button;
class OptionButton;

// Lists the build targets of the AuroraOS SDK. sfdk can take a few seconds to
// answer, so the list is requested in a thread on demand.
class EditorPropertyAuroraOSBuildTarget : public EditorProperty {
	GDCLASS(EditorPropertyAuroraOSBuildTarget, EditorProperty);

	OptionButton *options = nullptr;
	Button *refresh_button = nullptr;

	Thread thread;
	String sfdk;
	PackedStringArray targets;
	bool loaded = false;

	static void _thread_func(void *p_userdata);
	void _refresh();
	void _targets_received();
	void _about_to_popup();
	void _option_selected(int p_index);
	void _update_options();

protected:
	void _notification(int p_what);

public:
	virtual void update_property() override;

	EditorPropertyAuroraOSBuildTarget();
	~EditorPropertyAuroraOSBuildTarget();
};

// Placeholder of the build target setting, it also tells the property apart in
// the Editor Settings dialog where paths are relative to the selected section.
#define AURORAOS_BUILD_TARGET_HINT "AuroraOS-5.1.3.85-MB2"

class EditorInspectorPluginAuroraOS : public EditorInspectorPlugin {
	GDCLASS(EditorInspectorPluginAuroraOS, EditorInspectorPlugin);

public:
	virtual bool can_handle(Object *p_object) override;
	virtual bool parse_property(Object *p_object, const Variant::Type p_type, const String &p_path, const PropertyHint p_hint, const String &p_hint_text, const BitField<PropertyUsageFlags> p_usage, const bool p_wide = false) override;
};
