/**************************************************************************/
/*  export.cpp                                                            */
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


#include "export.h"

#include "editor_property_build_target.h"
#include "export_plugin.h"

#include "core/io/file_access.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "editor/export/editor_export.h"
#include "editor/settings/editor_settings.h"

void register_auroraos_exporter_types() {
	GDREGISTER_VIRTUAL_CLASS(EditorExportPlatformAuroraOS);
}

void register_auroraos_exporter() {
	String default_sfdk = OS::get_singleton()->get_environment("HOME").path_join("AuroraOS/bin/sfdk");
	EDITOR_DEF_BASIC("export/auroraos/sfdk", FileAccess::exists(default_sfdk) ? default_sfdk : String());
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/auroraos/sfdk", PROPERTY_HINT_GLOBAL_FILE));
	// Build target name without the architecture suffix.
	EDITOR_DEF_BASIC("export/auroraos/build_target", "");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/auroraos/build_target", PROPERTY_HINT_PLACEHOLDER_TEXT, AURORAOS_BUILD_TARGET_HINT));
	Ref<EditorInspectorPluginAuroraOS> inspector_plugin;
	inspector_plugin.instantiate();
	EditorInspector::add_inspector_plugin(inspector_plugin);

	for (const char *arch : { "arm64", "arm32" }) {
		for (const char *target : { "debug", "release" }) {
			String setting = vformat("export/auroraos/templates/%s_%s", target, arch);
			EDITOR_DEF_BASIC(setting, "");
			EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, setting, PROPERTY_HINT_GLOBAL_FILE));
		}
		// Signed runtime package (ru.sashikknox.godot) with the debug template, it is
		// installed on the device to run projects from the editor. When empty, it is
		// looked up in the export templates directory.
		String setting = vformat("export/auroraos/templates/runtime_package_%s", arch);
		EDITOR_DEF_BASIC(setting, "");
		EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, setting, PROPERTY_HINT_GLOBAL_FILE, "*.rpm"));
	}

	// Settings of earlier versions of the exporter.
	for (const char *setting : { "export/auroraos/device/host", "export/auroraos/device/runtime_package_arm64", "export/auroraos/device/runtime_package_arm32" }) {
		if (EditorSettings::get_singleton()->has_setting(setting)) {
			EditorSettings::get_singleton()->erase(setting);
		}
	}

	// Device to run projects on with the remote debugger and to install exported
	// packages on. It needs SSH access with a key, 192.168.2.15 is the address of
	// the device connected with a USB cable in the developer mode.
	EDITOR_DEF_BASIC("export/auroraos/device/ip_address", "192.168.2.15");
	EDITOR_DEF_BASIC("export/auroraos/device/ssh_user", "defaultuser");
	EDITOR_DEF_BASIC("export/auroraos/device/ssh_port", 22);
	EDITOR_DEF_BASIC("export/auroraos/device/ssh_extra_args", "");
	// Auto reads the system bitness from DeviceInfo, the kernel architecture
	// doesn't tell whether the userspace is aarch64 or armv7hl.
	EDITOR_DEF_BASIC("export/auroraos/device/architecture", 0);
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::INT, "export/auroraos/device/architecture", PROPERTY_HINT_ENUM, "Auto,aarch64,armv7hl"));
	EDITOR_DEF_BASIC("export/auroraos/device/runtime", "/usr/bin/ru.sashikknox.godot");
	EDITOR_DEF_BASIC("export/auroraos/device/install_exported_package", true);

	Ref<EditorExportPlatformAuroraOS> platform;
	platform.instantiate();
	platform->set_name("AuroraOS");
	platform->set_os_name("AuroraOS");
	platform->set_chmod_flags(0755);

	EditorExport::get_singleton()->add_export_platform(platform);
}
