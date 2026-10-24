/**************************************************************************/
/*  export_plugin.cpp                                                     */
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


#include "export_plugin.h"

#include "logo_svg.gen.h"

#include "core/config/project_settings.h"
#include "editor/editor_node.h"
#include "editor/themes/editor_scale.h"
#include "scene/resources/image_texture.h"

#include "modules/svg/image_loader_svg.h"

// The package name is <organization>.<application>, the application can only
// write to ~/.local/share/<organization>/<application> and alike.
static bool _is_valid_org_name(const String &p_name) {
	if (p_name.is_empty() || p_name.begins_with(".") || p_name.ends_with(".") || p_name.contains("..") || !p_name.contains(".")) {
		return false;
	}
	for (int i = 0; i < p_name.length(); i++) {
		char32_t c = p_name[i];
		if (!is_ascii_lower_case(c) && !is_digit(c) && c != '.' && c != '-') {
			return false;
		}
	}
	return true;
}

static bool _is_valid_app_name(const String &p_name) {
	if (p_name.is_empty()) {
		return false;
	}
	for (int i = 0; i < p_name.length(); i++) {
		char32_t c = p_name[i];
		if (!is_ascii_alphanumeric_char(c) && c != '_' && c != '-') {
			return false;
		}
	}
	return true;
}

String EditorExportPlatformAuroraOS::_get_org_name(const Ref<EditorExportPreset> &p_preset) const {
	return String(p_preset->get("package/organization")).strip_edges();
}

String EditorExportPlatformAuroraOS::_get_app_name(const Ref<EditorExportPreset> &p_preset) const {
	String app_name = String(p_preset->get("package/name")).strip_edges();
	if (app_name.is_empty()) {
		app_name = String(get_project_setting(p_preset, "application/config/name")).to_lower().validate_ascii_identifier();
	}
	return app_name;
}

void EditorExportPlatformAuroraOS::get_export_options(List<ExportOption> *r_options) const {
	EditorExportPlatformPC::get_export_options(r_options);

	// Devices support ETC2/ASTC only.
	for (ExportOption &option : *r_options) {
		if (option.option.name == "texture_format/s3tc_bptc") {
			option.default_value = false;
		} else if (option.option.name == "texture_format/etc2_astc") {
			option.default_value = true;
		}
	}

	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "binary_format/architecture", PROPERTY_HINT_ENUM, "arm64,arm32"), "arm64"));

	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/organization", PROPERTY_HINT_PLACEHOLDER_TEXT, "org.example"), "", false, true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/name", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use the project name"), "", false, true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/launcher_name", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use the project name"), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/version", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use the project version"), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::INT, "package/release", PROPERTY_HINT_RANGE, "1,100000,1,or_greater"), 1));
}

List<String> EditorExportPlatformAuroraOS::get_binary_extensions(const Ref<EditorExportPreset> &p_preset) const {
	List<String> list;
	list.push_back(p_preset->get("binary_format/architecture"));
	return list;
}

bool EditorExportPlatformAuroraOS::get_export_option_visibility(const EditorExportPreset *p_preset, const String &p_option) const {
	if (p_option == "debug/export_console_wrapper" || p_option == "binary_format/embed_pck") {
		return false;
	}
	return true;
}

String EditorExportPlatformAuroraOS::get_export_option_warning(const EditorExportPreset *p_preset, const StringName &p_name) const {
	if (p_name == "package/organization") {
		if (!_is_valid_org_name(String(p_preset->get("package/organization")).strip_edges())) {
			return TTR("Organization must be a reverse domain name of lower case letters, digits and dots, e.g. \"org.example\".");
		}
	} else if (p_name == "package/name") {
		String app_name = String(p_preset->get("package/name")).strip_edges();
		if (!app_name.is_empty() && !_is_valid_app_name(app_name)) {
			return TTR("Package name may only contain letters, digits, \"_\" and \"-\".");
		}
	}
	return EditorExportPlatformPC::get_export_option_warning(p_preset, p_name);
}

bool EditorExportPlatformAuroraOS::has_valid_project_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error) const {
	String err;
	if (!_is_valid_org_name(_get_org_name(p_preset))) {
		err += TTR("Invalid package organization.") + "\n";
	}
	if (!_is_valid_app_name(_get_app_name(p_preset))) {
		err += TTR("Invalid package name.") + "\n";
	}
	if (!err.is_empty()) {
		r_error = err;
		return false;
	}
	return true;
}

String EditorExportPlatformAuroraOS::get_template_file_name(const String &p_target, const String &p_arch) const {
	return "auroraos_" + p_target + "." + p_arch;
}

HashMap<String, Variant> EditorExportPlatformAuroraOS::get_custom_project_settings(const Ref<EditorExportPreset> &p_preset) const {
	HashMap<String, Variant> settings;
	// The sandbox allows writing to ~/.local/share/<organization>/<application> only.
	settings["application/config/use_custom_user_dir"] = true;
	settings["application/config/custom_user_dir_name"] = _get_org_name(p_preset).path_join(_get_app_name(p_preset));
	return settings;
}

void EditorExportPlatformAuroraOS::get_platform_features(List<String> *r_features) const {
	r_features->push_back("mobile");
	r_features->push_back("auroraos");
}

void EditorExportPlatformAuroraOS::initialize() {
	if (EditorNode::get_singleton()) {
		Ref<Image> img = memnew(Image);
		const bool upsample = !Math::is_equal_approx(Math::round(EDSCALE), EDSCALE);

		ImageLoaderSVG::create_image_from_string(img, _auroraos_logo_svg, EDSCALE, upsample, false);
		set_logo(ImageTexture::create_from_image(img));
	}
}
