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
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/io/ip_address.h"
#include "core/os/os.h"
#include "core/os/shared_object.h"
#include "core/os/time.h"
#include "core/version.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/export/editor_export.h"
#include "editor/file_system/editor_paths.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_icons.h"
#include "editor/themes/editor_scale.h"
#include "scene/resources/image_texture.h"

#include "modules/svg/image_loader_svg.h"
#include "servers/display/display_server.h"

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

static bool _is_valid_version(const String &p_version) {
	if (p_version.is_empty()) {
		return false;
	}
	for (int i = 0; i < p_version.length(); i++) {
		char32_t c = p_version[i];
		if (!is_ascii_alphanumeric_char(c) && c != '.' && c != '_' && c != '+' && c != '~') {
			return false;
		}
	}
	return true;
}

static String _get_rpm_arch(const String &p_arch) {
	return p_arch == "arm32" ? "armv7hl" : "aarch64";
}

// For ssh_run_on_remote(): on Unix it runs ssh through the shell with each
// argument wrapped in double quotes, so characters special within double quotes
// must be escaped to reach the device. ssh_run_on_remote_no_wait() needs no escaping.
static String _remote_command(const String &p_command) {
#ifdef WINDOWS_ENABLED
	return p_command;
#else
	return p_command.replace("\\", "\\\\").replace("\"", "\\\"").replace("$", "\\$").replace("`", "\\`");
#endif
}

static const int icon_sizes[] = { 86, 108, 128, 172 };

static const char *architectures[] = { "arm64", "arm32" };

static const char *sandbox_permissions[] = {
	"Audio",
	"Bluetooth",
	"Camera",
	"DeviceInfo",
	"Documents",
	"Downloads",
	"Internet",
	"Location",
	"MediaIndexing",
	"Microphone",
	"Music",
	"NFC",
	"Pictures",
	"PublicDir",
	"RemovableMedia",
	"Sensors",
	"UserDirs",
	"Videos",
	"WebView",
};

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

String EditorExportPlatformAuroraOS::_get_launcher_name(const Ref<EditorExportPreset> &p_preset) const {
	String launcher_name = String(p_preset->get("package/launcher_name")).strip_edges();
	if (launcher_name.is_empty()) {
		launcher_name = get_project_setting(p_preset, "application/config/name");
	}
	return launcher_name;
}

String EditorExportPlatformAuroraOS::_get_version(const Ref<EditorExportPreset> &p_preset) const {
	String version = String(p_preset->get("package/version")).strip_edges();
	if (version.is_empty()) {
		version = String(get_project_setting(p_preset, "application/config/version")).strip_edges();
	}
	return version.is_empty() ? String("1.0.0") : version;
}

Vector<String> EditorExportPlatformAuroraOS::_get_architectures(const Ref<EditorExportPreset> &p_preset) const {
	Vector<String> archs;
	for (const char *arch : architectures) {
		if (p_preset->get(vformat("binary_format/%s", arch))) {
			archs.push_back(arch);
		}
	}
	return archs;
}

String EditorExportPlatformAuroraOS::_get_template_path(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_arch) const {
	String target = p_debug ? "debug" : "release";
	String path = String(EDITOR_GET(vformat("export/auroraos/templates/%s_%s", target, p_arch))).strip_edges();
	if (path.is_empty()) {
		path = find_export_template(get_template_file_name(target, p_arch));
	}
	return path;
}

Error EditorExportPlatformAuroraOS::_copy_template(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_arch, const String &p_path) {
	String template_path = _get_template_path(p_preset, p_debug, p_arch);
	if (template_path.is_empty() || !FileAccess::exists(template_path)) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Prepare Template"), vformat(TTR("Template file not found: \"%s\"."), template_path));
		return ERR_FILE_NOT_FOUND;
	}

	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	Error err = da->copy(template_path, p_path, get_chmod_flags());
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Prepare Template"), TTR("Failed to copy export template."));
	}
	return err;
}

void EditorExportPlatformAuroraOS::get_preset_features(const Ref<EditorExportPreset> &p_preset, List<String> *r_features) const {
	if (p_preset->get("texture_format/s3tc_bptc")) {
		r_features->push_back("s3tc");
		r_features->push_back("bptc");
	}
	if (p_preset->get("texture_format/etc2_astc")) {
		r_features->push_back("etc2");
		r_features->push_back("astc");
	}
	if (!p_preset->is_dedicated_server() && p_preset->get("shader_baker/enabled")) {
		r_features->push_back("shader_baker");
	}
	for (const String &arch : _get_architectures(p_preset)) {
		r_features->push_back(arch);
	}
}

void EditorExportPlatformAuroraOS::get_export_options(List<ExportOption> *r_options) const {
	EditorExportPlatformPC::get_export_options(r_options);

	for (List<ExportOption>::Element *E = r_options->front(); E;) {
		List<ExportOption>::Element *next = E->next();
		ExportOption &option = E->get();
		// Devices support ETC2/ASTC only.
		if (option.option.name == "texture_format/s3tc_bptc") {
			option.default_value = false;
		} else if (option.option.name == "texture_format/etc2_astc") {
			option.default_value = true;
		} else if (option.option.name == "custom_template/debug" || option.option.name == "custom_template/release") {
			// Templates are set per architecture in Editor Settings.
			E->erase();
		}
		E = next;
	}

	for (const char *arch : architectures) {
		r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, vformat("binary_format/%s", arch)), String(arch) == "arm64"));
	}

	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/organization", PROPERTY_HINT_PLACEHOLDER_TEXT, "org.example"), "", false, true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/name", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use the project name"), "", false, true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/launcher_name", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use the project name"), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package/version", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use the project version"), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::INT, "package/release", PROPERTY_HINT_RANGE, "1,100000,1,or_greater"), 1));

	for (int size : icon_sizes) {
		r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, vformat("launcher_icons/icon_%dx%d", size, size), PROPERTY_HINT_FILE, "*.png,*.svg,*.webp"), ""));
	}

	for (const char *permission : sandbox_permissions) {
		r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, vformat("permissions/%s", permission)), String(permission) == "Audio"));
	}

	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "package_signing/enabled"), true, true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "package_signing/use_sdk_keys"), true, true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package_signing/key", PROPERTY_HINT_GLOBAL_FILE, "*.pem", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_SECRET), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package_signing/certificate", PROPERTY_HINT_GLOBAL_FILE, "*.pem", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_SECRET), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package_signing/password", PROPERTY_HINT_PASSWORD, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_SECRET), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "package_signing/password_file", PROPERTY_HINT_GLOBAL_FILE, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_SECRET), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "package_validation/enabled"), true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "device/install_after_export"), false));

}

List<String> EditorExportPlatformAuroraOS::get_binary_extensions(const Ref<EditorExportPreset> &p_preset) const {
	List<String> list;
	list.push_back("rpm");
	return list;
}

bool EditorExportPlatformAuroraOS::get_export_option_visibility(const EditorExportPreset *p_preset, const String &p_option) const {
	if (p_option == "debug/export_console_wrapper" || p_option == "binary_format/embed_pck") {
		return false;
	}
	if (p_preset && p_option.begins_with("package_signing/") && p_option != "package_signing/enabled") {
		if (!p_preset->get("package_signing/enabled")) {
			return false;
		}
		return p_option == "package_signing/use_sdk_keys" || !p_preset->get("package_signing/use_sdk_keys");
	}
	// Only signed packages can be installed.
	if (p_preset && p_option == "device/install_after_export") {
		return p_preset->get("package_signing/enabled");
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

bool EditorExportPlatformAuroraOS::has_valid_export_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error, bool &r_missing_templates, bool p_debug) const {
	String err;
	bool valid = true;

	Vector<String> archs = _get_architectures(p_preset);
	if (archs.is_empty()) {
		valid = false;
		err += TTR("Select at least one architecture to export.") + "\n";
	}

	r_missing_templates = false;
	for (const String &arch : archs) {
		bool dvalid = FileAccess::exists(_get_template_path(p_preset, true, arch));
		bool rvalid = FileAccess::exists(_get_template_path(p_preset, false, arch));
		if (!dvalid && !rvalid) {
			valid = false;
			r_missing_templates = true;
			err += vformat(TTR("No export template found for %s."), arch) + "\n";
		}
	}

	if (!p_preset->get("texture_format/s3tc_bptc") && !p_preset->get("texture_format/etc2_astc")) {
		valid = false;
		err += TTR("A texture format must be selected to export the project. Please select at least one texture format.") + "\n";
	}

	String sfdk = EDITOR_GET("export/auroraos/sfdk");
	if (sfdk.is_empty() || !FileAccess::exists(sfdk)) {
		valid = false;
		err += TTR("Path to the AuroraOS SDK sfdk tool is not set or invalid in Editor Settings (export/auroraos/sfdk).") + "\n";
	}
	if (String(EDITOR_GET("export/auroraos/build_target")).strip_edges().is_empty()) {
		valid = false;
		err += TTR("AuroraOS build target is not set in Editor Settings (export/auroraos/build_target).") + "\n";
	}

	if (!err.is_empty()) {
		r_error = err;
	}
	return valid;
}

bool EditorExportPlatformAuroraOS::has_valid_project_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error) const {
	String err;
	if (!_is_valid_org_name(_get_org_name(p_preset))) {
		err += TTR("Invalid package organization.") + "\n";
	}
	if (!_is_valid_app_name(_get_app_name(p_preset))) {
		err += TTR("Invalid package name.") + "\n";
	}
	if (!_is_valid_version(_get_version(p_preset))) {
		err += TTR("Package version may only contain letters, digits, \".\", \"_\", \"+\" and \"~\".") + "\n";
	}
	if (!err.is_empty()) {
		r_error = err;
		return false;
	}
	return true;
}

// sfdk refuses to run outside the SDK workspace, p_dir is used as its working directory.
Error EditorExportPlatformAuroraOS::_run_sfdk(const String &p_task, const String &p_dir, const Vector<String> &p_args, String *r_output) {
	String sfdk = EDITOR_GET("export/auroraos/sfdk");

	List<String> args;
	args.push_back("-C");
	args.push_back(p_dir);
	Vector<String> printed_args;
	for (const String &arg : p_args) {
		args.push_back(arg);
		printed_args.push_back(arg.begins_with("KEY_PASSPHRASE=") ? String("KEY_PASSPHRASE=***") : arg);
	}

	String output;
	int exit_code = -1;
	Error err = OS::get_singleton()->execute(sfdk, args, &output, &exit_code, true);
	print_verbose(vformat("sfdk %s\n%s", String(" ").join(printed_args), output));
	if (r_output) {
		*r_output = output;
	}
	if (err != OK || exit_code != 0) {
		add_message(EXPORT_MESSAGE_ERROR, p_task, vformat(TTR("sfdk failed with exit code %d:\n%s"), exit_code, output));
		return err != OK ? err : FAILED;
	}
	return OK;
}

String EditorExportPlatformAuroraOS::_get_signing_file(const Ref<EditorExportPreset> &p_preset, const String &p_option, const String &p_sdk_file) const {
	if (p_preset->get("package_signing/use_sdk_keys")) {
		// The developer key and certificate shipped with the SDK.
		String sfdk = EDITOR_GET("export/auroraos/sfdk");
		return sfdk.get_base_dir().get_base_dir().path_join("package-signing").path_join(p_sdk_file);
	}
	return String(p_preset->get(p_option)).strip_edges();
}

Error EditorExportPlatformAuroraOS::_sign_package(const Ref<EditorExportPreset> &p_preset, const String &p_dir, const String &p_target, const String &p_rpm_path) {
	String key = _get_signing_file(p_preset, "package_signing/key", "regular_key.pem");
	String cert = _get_signing_file(p_preset, "package_signing/certificate", "regular_cert.pem");
	if (!FileAccess::exists(key) || !FileAccess::exists(cert)) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Package Signing"), vformat(TTR("Signing key \"%s\" or certificate \"%s\" not found."), key, cert));
		return ERR_FILE_NOT_FOUND;
	}

	String password;
	String password_file;
	if (!p_preset->get("package_signing/use_sdk_keys")) {
		password = p_preset->get("package_signing/password");
		password_file = String(p_preset->get("package_signing/password_file")).strip_edges();
	}
	if (password.is_empty() && !password_file.is_empty()) {
		Error err;
		password = FileAccess::get_file_as_string(password_file, &err).strip_edges();
		if (err != OK) {
			add_message(EXPORT_MESSAGE_ERROR, TTR("Package Signing"), vformat(TTR("Can't read the password file \"%s\"."), password_file));
			return err;
		}
	}

	Vector<String> args = { "engine", "exec", "sb2", "-t", p_target };
	if (!password.is_empty()) {
		// The key passphrase is read from the environment, there is no option for it.
		args.append_array({ "env", "KEY_PASSPHRASE=" + password });
	}
	args.append_array({ "rpmsign-external", "sign", "--key", key, "--cert", cert, p_rpm_path });
	return _run_sfdk(TTR("Package Signing"), p_dir, args);
}

Error EditorExportPlatformAuroraOS::_validate_package(const String &p_dir, const String &p_target, const String &p_rpm_path) {
	String output;
	Error err = _run_sfdk(TTR("Package Validation"), p_dir, { "engine", "exec", "sb2", "-t", p_target, "rpm-validator", "-p", "regular", p_rpm_path }, &output);
	if (err != OK) {
		return err;
	}

	bool failed = false;
	for (const String &line : output.split("\n")) {
		String message = line.strip_edges();
		if (message.begins_with("(ERROR)") || message.begins_with("(CRITICAL)")) {
			add_message(EXPORT_MESSAGE_ERROR, TTR("Package Validation"), message);
			failed = true;
		} else if (message.begins_with("(WARNING)")) {
			add_message(EXPORT_MESSAGE_WARNING, TTR("Package Validation"), message);
		}
	}
	return failed ? ERR_INVALID_DATA : OK;
}

Error EditorExportPlatformAuroraOS::_save_icons(const Ref<EditorExportPreset> &p_preset, const String &p_root, const String &p_package) {
	String project_icon = get_project_setting(p_preset, "application/config/icon");
	for (int size : icon_sizes) {
		String path = String(p_preset->get(vformat("launcher_icons/icon_%dx%d", size, size))).strip_edges();
		if (path.is_empty()) {
			path = project_icon;
		}

		Ref<Image> image;
		if (!path.is_empty()) {
			image = Image::load_from_file(ProjectSettings::get_singleton()->globalize_path(path));
		} else {
			image.instantiate();
			ImageLoaderSVG::create_image_from_string(image, get_default_project_icon(), size / 128.0, false, false);
		}
		if (image.is_null() || image->is_empty()) {
			add_message(EXPORT_MESSAGE_ERROR, TTR("Icons"), vformat(TTR("Can't load the launcher icon \"%s\"."), path));
			return ERR_FILE_CANT_OPEN;
		}
		if (image->get_width() != size || image->get_height() != size) {
			image->resize(size, size, Image::INTERPOLATE_LANCZOS);
		}

		String icon_path = p_root.path_join(vformat("usr/share/icons/hicolor/%dx%d/apps", size, size));
		DirAccess::make_dir_recursive_absolute(icon_path);
		Error err = image->save_png(icon_path.path_join(p_package + ".png"));
		if (err != OK) {
			add_message(EXPORT_MESSAGE_ERROR, TTR("Icons"), vformat(TTR("Can't save the launcher icon to \"%s\"."), icon_path));
			return err;
		}
	}
	return OK;
}

Error EditorExportPlatformAuroraOS::_save_desktop_file(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, const String &p_package) {
	bool uses_sensors = false;
	for (const char *sensor : { "accelerometer", "gravity", "gyroscope" }) {
		uses_sensors = uses_sensors || bool(get_project_setting(p_preset, vformat("input_devices/sensors/enable_%s", sensor)));
	}

	Vector<String> permissions;
	for (const char *permission : sandbox_permissions) {
		bool required = false;
		if (String(permission) == "Internet") {
			// The remote debugger connects to the editor over the network.
			required = p_debug;
		} else if (String(permission) == "Sensors") {
			required = uses_sensors;
		}
		if (required || p_preset->get(vformat("permissions/%s", permission))) {
			permissions.push_back(permission);
		}
	}

	String text;
	text += "[Desktop Entry]\n";
	text += "Type=Application\n";
	text += "Name=" + _get_launcher_name(p_preset) + "\n";
	if (String(p_preset->get("package/launcher_name")).strip_edges().is_empty()) {
		Dictionary names = get_project_setting(p_preset, "application/config/name_localized");
		for (const KeyValue<Variant, Variant> &E : names) {
			text += vformat("Name[%s]=%s\n", E.key, E.value);
		}
	}
	text += "Icon=" + p_package + "\n";
	text += "Exec=" + p_package + " --main-pack /usr/share/" + p_package + "/" + p_package + ".pck\n";
	text += "X-Nemo-Application-Type=no-invoker\n";
	text += "\n";
	text += "[X-Application]\n";
	text += "Permissions=" + String(";").join(permissions) + "\n";
	text += "OrganizationName=" + _get_org_name(p_preset) + "\n";
	text += "ApplicationName=" + _get_app_name(p_preset) + "\n";

	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE, &err);
	if (f.is_null()) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Desktop File"), vformat(TTR("Can't write \"%s\"."), p_path));
		return err;
	}
	f->store_string(text);
	return OK;
}

Error EditorExportPlatformAuroraOS::_save_spec(const Ref<EditorExportPreset> &p_preset, const String &p_path, const String &p_package, const String &p_release) {
	String text;
	text += "Name: " + p_package + "\n";
	text += "Summary: " + _get_launcher_name(p_preset) + "\n";
	text += "Version: " + _get_version(p_preset) + "\n";
	text += "Release: " + p_release + "\n";
	text += "License: Proprietary\n";
	text += "Group: Amusements/Games\n";
	text += "BuildRequires: patchelf\n";
	// libxkbcommon is not an allowed dependency, it is shipped in the package.
	text += "%define __requires_exclude ^libxkbcommon.*$\n";
	text += "%define __provides_exclude_from ^%{_datadir}/%{name}/lib/.*\\\\.so.*$\n";
	text += "%define debug_package %{nil}\n";
	text += "\n";
	text += "%description\n";
	text += _get_launcher_name(p_preset) + "\n";
	text += "\n";
	text += "%install\n";
	text += "cp -a %{_topdir}/files/. %{buildroot}/\n";
	text += "install -m 0755 -D %{_libdir}/libxkbcommon.so.0* -t %{buildroot}%{_datadir}/%{name}/lib/\n";
	text += "patchelf --force-rpath --set-rpath /usr/share/%{name}/lib %{buildroot}%{_bindir}/%{name}\n";
	text += "\n";
	text += "%files\n";
	text += "%defattr(644,root,root,755)\n";
	text += "%attr(755,root,root) %{_bindir}/%{name}\n";
	text += "%{_datadir}/%{name}\n";
	text += "%{_datadir}/applications/%{name}.desktop\n";
	for (int size : icon_sizes) {
		text += vformat("%%{_datadir}/icons/hicolor/%dx%d/apps/%%{name}.png\n", size, size);
	}

	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE, &err);
	if (f.is_null()) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Spec File"), vformat(TTR("Can't write \"%s\"."), p_path));
		return err;
	}
	f->store_string(text);
	return OK;
}

Error EditorExportPlatformAuroraOS::_export_architecture(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_arch, const String &p_pck_path, const String &p_output_dir, const String &p_release, String &r_rpm_path) {
	const String package = _get_org_name(p_preset) + "." + _get_app_name(p_preset);
	const String rpm_arch = _get_rpm_arch(p_arch);
	const String target = String(EDITOR_GET("export/auroraos/build_target")).strip_edges() + "-" + rpm_arch + ".default";

	// sfdk only works with paths inside the SDK workspace, the home directory by default.
	String build_dir = p_pck_path.get_base_dir().path_join(rpm_arch);
	String files_dir = build_dir.path_join("files");
	String data_dir = files_dir.path_join("usr/share").path_join(package);
	DirAccess::make_dir_recursive_absolute(files_dir.path_join("usr/bin"));
	DirAccess::make_dir_recursive_absolute(files_dir.path_join("usr/share/applications"));
	DirAccess::make_dir_recursive_absolute(data_dir);
	DirAccess::make_dir_recursive_absolute(build_dir.path_join("SPECS"));

	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	Error err = _copy_template(p_preset, p_debug, p_arch, files_dir.path_join("usr/bin").path_join(package));
	if (err == OK) {
		err = da->copy(p_pck_path, data_dir.path_join(package + ".pck"));
	}
	if (err == OK) {
		err = _save_icons(p_preset, files_dir, package);
	}
	if (err == OK) {
		err = _save_desktop_file(p_preset, p_debug, files_dir.path_join("usr/share/applications").path_join(package + ".desktop"), package);
	}
	String spec_path = build_dir.path_join("SPECS").path_join(package + ".spec");
	if (err == OK) {
		err = _save_spec(p_preset, spec_path, package, p_release);
	}
	if (err != OK) {
		return err;
	}

	err = _run_sfdk(TTR("Build Dependencies"), build_dir, { "engine", "exec", "sb2", "-t", target, "-m", "sdk-install", "-R", "zypper", "--non-interactive", "in", "patchelf" });
	if (err != OK) {
		return err;
	}
	err = _run_sfdk(TTR("RPM Package"), build_dir, { "engine", "exec", "sb2", "-t", target, "rpmbuild", "--define", "_topdir " + build_dir, "-bb", spec_path });
	if (err != OK) {
		return err;
	}

	String rpm_name = vformat("%s-%s-%s.%s.rpm", package, _get_version(p_preset), p_release, rpm_arch);
	String rpm_path = build_dir.path_join("RPMS").path_join(rpm_arch).path_join(rpm_name);

	if (p_preset->get("package_signing/enabled")) {
		err = _sign_package(p_preset, build_dir, target, rpm_path);
		// The validator requires a signed package.
		if (err == OK && p_preset->get("package_validation/enabled")) {
			err = _validate_package(build_dir, target, rpm_path);
		}
		if (err != OK) {
			return err;
		}
	}

	err = da->copy(rpm_path, p_output_dir.path_join(rpm_name));
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("RPM Package"), vformat(TTR("Can't copy \"%s\" to \"%s\"."), rpm_path, p_output_dir));
		return err;
	}
	r_rpm_path = p_output_dir.path_join(rpm_name);
	add_message(EXPORT_MESSAGE_INFO, TTR("RPM Package"), vformat(TTR("Exported \"%s\"."), r_rpm_path));
	return OK;
}

// One package per selected architecture is written to the directory of p_path,
// named <package>-<version>-<release>.<arch>.rpm.
Error EditorExportPlatformAuroraOS::export_project(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, BitField<EditorExportPlatform::DebugFlags> p_flags, bool p_notify) {
	ExportNotifier notifier(*this, p_preset, p_debug, p_path, p_flags, p_notify);

	const String package = _get_org_name(p_preset) + "." + _get_app_name(p_preset);
	Vector<String> archs = _get_architectures(p_preset);

	EditorProgress ep("export", TTR("Exporting for AuroraOS"), archs.size() + 2, true);

	String build_root = EditorPaths::get_singleton()->get_cache_dir().path_join("auroraos").path_join(package);
	if (DirAccess::exists(build_root)) {
		Ref<DirAccess> da = DirAccess::open(build_root);
		da->erase_contents_recursive();
	}
	DirAccess::make_dir_recursive_absolute(build_root);

	if (ep.step(TTR("Exporting project..."), 0)) {
		return ERR_SKIP;
	}
	HashMap<String, String> packages;
	Vector<SharedObject> so_files;
	String pck_path = build_root.path_join(package + ".pck");
	Error err = save_pack(p_preset, p_debug, pck_path, &so_files);
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Export"), TTR("Could not save the PCK file."));
		return err;
	}
	if (!so_files.is_empty()) {
		add_message(EXPORT_MESSAGE_WARNING, TTR("Export"), TTR("GDExtension libraries are not supported by the AuroraOS export yet and were skipped."));
	}

	for (int i = 0; i < archs.size(); i++) {
		if (ep.step(vformat(TTR("Building %s package..."), _get_rpm_arch(archs[i])), i + 1)) {
			return ERR_SKIP;
		}
		String rpm_path;
		err = _export_architecture(p_preset, p_debug, archs[i], pck_path, p_path.get_base_dir(), itos(p_preset->get("package/release")), rpm_path);
		if (err != OK) {
			return err;
		}
		packages[archs[i]] = rpm_path;
	}

	// Command line exports do not touch the device.
	if (p_preset->get("package_signing/enabled") && p_preset->get("device/install_after_export") && DisplayServer::get_singleton()->get_name() != "headless") {
		ep.step(TTR("Installing the package on the device, confirm the installation on the device..."), archs.size());
		_install_exported_package(p_preset, packages);
	}
	return OK;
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

Ref<Texture2D> EditorExportPlatformAuroraOS::get_run_icon() const {
	return run_icon;
}

bool EditorExportPlatformAuroraOS::poll_export() {
	Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_runnable_preset_for_platform(this);

	int prev = menu_options;
	menu_options = preset.is_valid() ? 2 : 0;
	if (ssh_pid != 0 || !cleanup_command.host.is_empty()) {
		if (menu_options == 0) {
			cleanup();
		} else {
			menu_options += 1;
		}
	}
	return menu_options != prev;
}

Ref<Texture2D> EditorExportPlatformAuroraOS::get_option_icon(int p_index) const {
	return p_index == 2 ? stop_icon : EditorExportPlatform::get_option_icon(p_index);
}

int EditorExportPlatformAuroraOS::get_options_count() const {
	return menu_options;
}

String EditorExportPlatformAuroraOS::get_option_label(int p_index) const {
	switch (p_index) {
		case 0:
			return TTR("Run on AuroraOS device");
		case 1:
			return TTR("Run as package on AuroraOS device");
		default:
			return running_package ? TTR("Stop") : TTR("Stop and remove");
	}
}

String EditorExportPlatformAuroraOS::get_option_tooltip(int p_index) const {
	switch (p_index) {
		case 0:
			return TTR("Run the project with the Godot runtime on an AuroraOS device over SSH");
		case 1:
			return TTR("Export a signed debug package, install it on an AuroraOS device and run it in the sandbox");
		default:
			return running_package ? TTR("Stop the package on the device") : TTR("Stop the project and remove it from the device");
	}
}

void EditorExportPlatformAuroraOS::cleanup() {
	if (ssh_pid != 0 && OS::get_singleton()->is_process_running(ssh_pid)) {
		OS::get_singleton()->kill(ssh_pid);
		OS::get_singleton()->delay_usec(1000);
	}

	if (!cleanup_command.host.is_empty()) {
		ssh_run_on_remote(cleanup_command.host, cleanup_command.port, cleanup_command.ssh_args, _remote_command(cleanup_command.cmd_args));
	}
	ssh_pid = 0;
	cleanup_command = SSHCleanupCommand();
	running_package = false;
}

String EditorExportPlatformAuroraOS::_find_runtime_package(const String &p_arch, const String &p_package) const {
	String path = String(EDITOR_GET(vformat("export/auroraos/templates/runtime_package_%s", p_arch))).strip_edges();
	if (!path.is_empty()) {
		return path;
	}

	String templates_dir = EditorPaths::get_singleton()->get_export_templates_dir().path_join(GODOT_VERSION_FULL_CONFIG);
	String suffix = "." + _get_rpm_arch(p_arch) + ".rpm";
	String found;
	for (const String &file : DirAccess::get_files_at(templates_dir)) {
		// Versions from the SDK build sort by date, take the newest.
		if (file.begins_with(p_package + "-") && file.ends_with(suffix) && file > found) {
			found = file;
		}
	}
	return found.is_empty() ? String() : templates_dir.path_join(found);
}

// Returns <version>-<release> of an installed package, or an empty string.
String EditorExportPlatformAuroraOS::_get_installed_version(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, const String &p_package) const {
	String output;
	Error err = ssh_run_on_remote(p_host, p_port, p_ssh_args, _remote_command(vformat("gdbus call -y -d ru.omp.APM -o /ru/omp/APM -m ru.omp.APM.GetPackage '%s'", p_package)), &output);
	if (err != OK) {
		return String();
	}
	const String key = "'general.version': '";
	int from = output.find(key);
	if (from == -1) {
		return String();
	}
	from += key.length();
	int to = output.find("'", from);
	return to == -1 ? String() : output.substr(from, to - from);
}

String EditorExportPlatformAuroraOS::_get_device_host() const {
	String ip = String(EDITOR_GET("export/auroraos/device/ip_address")).strip_edges();
	String user = String(EDITOR_GET("export/auroraos/device/ssh_user")).strip_edges();
	if (ip.is_empty() || user.is_empty()) {
		return ip;
	}
	return user + "@" + ip;
}

Error EditorExportPlatformAuroraOS::_get_device_arch(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, ExportMessageType p_message_type, const String &p_task, String &r_arch) {
	int arch = EDITOR_GET("export/auroraos/device/architecture");
	if (arch > 0 && arch <= (int)std_size(architectures)) {
		r_arch = architectures[arch - 1];
		return OK;
	}

	String os_type;
	Error err = ssh_run_on_remote(p_host, p_port, p_ssh_args, _remote_command("gdbus call -y -d ru.omp.deviceinfo -o /ru/omp/deviceinfo/Features -m org.freedesktop.DBus.Properties.Get ru.omp.deviceinfo.Features osType 2>/dev/null || true"), &os_type);
	if (err != OK) {
		add_message(p_message_type, p_task, vformat(TTR("Can't connect to the device \"%s\" over SSH. Enable the developer mode on the device and set up SSH access with a key."), p_host));
		return err;
	}
	// (<uint32 64>,)
	os_type = os_type.get_slicec('>', 0);
	os_type = os_type.substr(MAX(os_type.rfind(" "), os_type.rfind("<")) + 1).remove_chars("'\"");
	if (os_type == "64") {
		r_arch = "arm64";
	} else if (os_type == "32") {
		r_arch = "arm32";
	} else {
		add_message(p_message_type, p_task, TTR("Can't detect the device architecture, DeviceInfo is not available on the device. Set it in Editor Settings > Export > AuroraOS > Device > Architecture."));
		return ERR_UNAVAILABLE;
	}
	return OK;
}

// Uploads a signed package and installs it with APM, the user confirms the
// installation on the device. p_version is <version>-<release> of the package.
Error EditorExportPlatformAuroraOS::_install_package(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, const String &p_rpm_path, const String &p_package, const String &p_version, String &r_output) {
	Error err = ssh_push_to_remote(p_host, p_port, p_ssh_args, p_rpm_path, "Downloads/" + p_rpm_path.get_file());
	if (err != OK) {
		r_output = TTR("Uploading the package failed.");
		return err;
	}
	// Waits while the user confirms the installation on the device.
	err = ssh_run_on_remote(p_host, p_port, p_ssh_args, _remote_command(vformat("gdbus call -y -t 300 -d ru.omp.APM -o /ru/omp/APM -m ru.omp.APM.Install \"$HOME/Downloads/%s\" \"{'ShowPrompt': <true>}\"", p_rpm_path.get_file())), &r_output);
	ssh_run_on_remote(p_host, p_port, p_ssh_args, _remote_command(vformat("rm -f \"$HOME/Downloads/%s\"", p_rpm_path.get_file())));
	if (err != OK) {
		return err;
	}
	return _get_installed_version(p_host, p_port, p_ssh_args, p_package) == p_version ? OK : FAILED;
}

Error EditorExportPlatformAuroraOS::_ensure_runtime(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, const String &p_runtime, EditorProgress &r_ep) {
	const String package = p_runtime.get_file();

	String arch;
	Error err = _get_device_arch(p_host, p_port, p_ssh_args, EXPORT_MESSAGE_ERROR, TTR("Run"), arch);
	if (err != OK) {
		return err;
	}

	String installed = _get_installed_version(p_host, p_port, p_ssh_args, package);
	String rpm_path = _find_runtime_package(arch, package);
	// <package>-<version>-<release>.<arch>.rpm
	String wanted = rpm_path.get_file().trim_prefix(package + "-").trim_suffix("." + _get_rpm_arch(arch) + ".rpm");

	if (rpm_path.is_empty() || !FileAccess::exists(rpm_path)) {
		if (installed.is_empty()) {
			add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), vformat(TTR("The Godot runtime package %s is not installed on the device and there is no package to install.\nPut the signed %s-<version>-<release>.%s.rpm into the export templates directory or set it in Editor Settings > Export > AuroraOS > Templates > Runtime Package, it is installed on the next run."), package, package, _get_rpm_arch(arch)));
			return ERR_FILE_NOT_FOUND;
		}
		if (!installed.begins_with(GODOT_VERSION_NUMBER)) {
			add_message(EXPORT_MESSAGE_WARNING, TTR("Run"), vformat(TTR("The Godot runtime %s on the device does not match the editor version %s, remote debugging may not work."), installed, GODOT_VERSION_NUMBER));
		}
		return OK;
	}
	if (installed == wanted) {
		return OK;
	}

	r_ep.step(TTR("Installing the Godot runtime, confirm the installation on the device..."), 0);
	String output;
	err = _install_package(p_host, p_port, p_ssh_args, rpm_path, package, wanted, output);
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), vformat(TTR("Could not install the Godot runtime package \"%s\" on the device: %s\nThe installation may have been declined on the device, or install the package manually."), rpm_path.get_file(), output.strip_edges()));
	}
	return err;
}

void EditorExportPlatformAuroraOS::_install_exported_package(const Ref<EditorExportPreset> &p_preset, const HashMap<String, String> &p_packages) {
	const String host = _get_device_host();
	if (host.is_empty()) {
		add_message(EXPORT_MESSAGE_WARNING, TTR("Install"), TTR("The device is not set. Set its address in Editor Settings > Export > AuroraOS > Device > IP Address."));
		return;
	}
	const String port = itos(EDITOR_GET("export/auroraos/device/ssh_port"));
	const Vector<String> extra_args = String(EDITOR_GET("export/auroraos/device/ssh_extra_args")).split(" ", false);

	String arch;
	if (_get_device_arch(host, port, extra_args, EXPORT_MESSAGE_WARNING, TTR("Install"), arch) != OK) {
		return;
	}
	if (!p_packages.has(arch)) {
		add_message(EXPORT_MESSAGE_WARNING, TTR("Install"), vformat(TTR("The device is %s, no package was exported for it."), _get_rpm_arch(arch)));
		return;
	}

	const String package = _get_org_name(p_preset) + "." + _get_app_name(p_preset);
	const String version = _get_version(p_preset) + "-" + itos(p_preset->get("package/release"));
	String output;
	if (_install_package(host, port, extra_args, p_packages[arch], package, version, output) != OK) {
		add_message(EXPORT_MESSAGE_WARNING, TTR("Install"), vformat(TTR("Could not install \"%s\" on the device: %s\nThe installation may have been declined on the device."), p_packages[arch].get_file(), output.strip_edges()));
		return;
	}
	add_message(EXPORT_MESSAGE_INFO, TTR("Install"), vformat(TTR("Installed \"%s\" on the device."), p_packages[arch].get_file()));
}

bool EditorExportPlatformAuroraOS::_check_run_configuration(BitField<EditorExportPlatform::DebugFlags> p_debug_flags) {
	bool configured = true;
	if (_get_device_host().is_empty()) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), TTR("The device is not set. Set its address in Editor Settings > Export > AuroraOS > Device > IP Address."));
		configured = false;
	}
	const bool use_remote = p_debug_flags.has_flag(DEBUG_FLAG_REMOTE_DEBUG) || p_debug_flags.has_flag(DEBUG_FLAG_DUMB_CLIENT);
	if (use_remote) {
		IPAddress debug_host = IPAddress(String(EDITOR_GET("network/debug/remote_host")));
		if (debug_host.is_valid() && String(debug_host).begins_with("127.")) {
			add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), TTR("The device can't reach the editor debugger on a loopback address. Select the network address of this computer in Editor Settings > Network > Debug > Remote Host."));
			configured = false;
		}
	}
	return configured;
}

// Exports a signed debug package for the device architecture, installs it and
// runs it in the sandbox with the remote debugger arguments.
Error EditorExportPlatformAuroraOS::_run_package(const Ref<EditorExportPreset> &p_preset, BitField<EditorExportPlatform::DebugFlags> p_debug_flags) {
	if (!p_preset->get("package_signing/enabled")) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), TTR("Only signed packages can be installed on the device. Enable Package Signing in the export preset."));
		return ERR_UNCONFIGURED;
	}

	EditorProgress ep("run", TTR("Running..."), 5);

	const String host = _get_device_host();
	const String package = _get_org_name(p_preset) + "." + _get_app_name(p_preset);
	const String port = itos(EDITOR_GET("export/auroraos/device/ssh_port"));
	const Vector<String> extra_args = String(EDITOR_GET("export/auroraos/device/ssh_extra_args")).split(" ", false);

	ep.step(TTR("Checking the device..."), 0);
	String arch;
	Error err = _get_device_arch(host, port, extra_args, EXPORT_MESSAGE_ERROR, TTR("Run"), arch);
	if (err != OK) {
		return err;
	}

	ep.step(TTR("Exporting project..."), 1);
	String build_root = EditorPaths::get_singleton()->get_cache_dir().path_join("auroraos").path_join(package + ".run");
	if (DirAccess::exists(build_root)) {
		Ref<DirAccess> da = DirAccess::open(build_root);
		da->erase_contents_recursive();
	}
	DirAccess::make_dir_recursive_absolute(build_root);
	const String pck_path = build_root.path_join(package + ".pck");
	{
		ExportNotifier notifier(*this, p_preset, true, pck_path, p_debug_flags);
		err = save_pack(p_preset, true, pck_path);
	}
	if (err != OK) {
		return err;
	}

	// APM doesn't reinstall the same version and removing the package removes
	// its data, a unique release installs as an update.
	const String release = itos(p_preset->get("package/release")) + "." + Time::get_singleton()->get_datetime_string_from_system().remove_chars("-:T");
	ep.step(vformat(TTR("Building %s package..."), _get_rpm_arch(arch)), 2);
	String rpm_path;
	err = _export_architecture(p_preset, true, arch, pck_path, build_root, release, rpm_path);
	if (err != OK) {
		return err;
	}

	ep.step(TTR("Installing the package, confirm the installation on the device..."), 3);
	String output;
	err = _install_package(host, port, extra_args, rpm_path, package, _get_version(p_preset) + "-" + release, output);
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), vformat(TTR("Could not install \"%s\" on the device: %s\nThe installation may have been declined on the device."), rpm_path.get_file(), output.strip_edges()));
		return err;
	}

	ep.step(TTR("Starting the package, allow its permissions on the device if asked..."), 4);
	Vector<String> args = { "/usr/bin/" + package, "--main-pack", "/usr/share/" + package + "/" + package + ".pck" };
	args.append_array(gen_export_flags(p_debug_flags));
	String params;
	for (const String &arg : args) {
		if (!params.is_empty()) {
			params += ", ";
		}
		params += "\"" + arg.replace("\\", "\\\\").replace("\"", "\\\"") + "\"";
	}
	String params_dict = vformat("{\"commandLineParams\": <[%s]>}", params).replace("'", "'\\''");
	err = ssh_run_on_remote(host, port, extra_args, _remote_command(vformat("gdbus call -e -t 120 -d ru.omp.RuntimeManager -o /ru/omp/RuntimeManager/Control1 -m ru.omp.RuntimeManager.Control1.StartDebug %s '%s'", package, params_dict)), &output);
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), vformat(TTR("Could not start \"%s\" on the device: %s\nRunning packages with the debugger needs AuroraOS 5.2 or later, and the permissions of the application must be allowed on the device."), package, output.strip_edges()));
		return err;
	}

	// ('<application instance>', {...})
	String instance = output.get_slicec('\'', 1);
	if (!instance.is_empty()) {
		cleanup_command.host = host;
		cleanup_command.port = port;
		cleanup_command.ssh_args = extra_args;
		cleanup_command.cmd_args = vformat("gdbus call -e -d ru.omp.RuntimeManager -o /ru/omp/RuntimeManager/Control1 -m ru.omp.RuntimeManager.Control1.Terminate '%s'", instance);
		running_package = true;
	}
	return OK;
}

// Uploads the PCK to the device and runs it with the Godot runtime package
// installed there, which connects back to the editor debugger.
Error EditorExportPlatformAuroraOS::run(const Ref<EditorExportPreset> &p_preset, int p_device, BitField<EditorExportPlatform::DebugFlags> p_debug_flags) {
	cleanup();
	if (p_device == 2) {
		return OK;
	}
	if (!_check_run_configuration(p_debug_flags)) {
		return ERR_UNCONFIGURED;
	}
	if (p_device == 1) {
		return _run_package(p_preset, p_debug_flags);
	}

	EditorProgress ep("run", TTR("Running..."), 5);

	const String host = _get_device_host();

	const String package = _get_org_name(p_preset) + "." + _get_app_name(p_preset);
	const String port = itos(EDITOR_GET("export/auroraos/device/ssh_port"));
	const Vector<String> extra_args = String(EDITOR_GET("export/auroraos/device/ssh_extra_args")).split(" ", false);
	const String runtime = String(EDITOR_GET("export/auroraos/device/runtime")).strip_edges();

	ep.step(TTR("Checking the device..."), 0);
	Error err = _ensure_runtime(host, port, extra_args, runtime, ep);
	if (err != OK) {
		return err;
	}

	// The runtime package can only write to its own sandbox data directory.
	String runtime_name = runtime.get_file();
	String runtime_data_dir = ".local/share/" + runtime_name.get_basename() + "/" + runtime_name.get_extension();
	String remote_dir;
	err = ssh_run_on_remote(host, port, extra_args, _remote_command(vformat("test -x \"%s\" && mkdir -p \"%s/%s\" && cd \"%s/%s\" && pwd", runtime, runtime_data_dir, package, runtime_data_dir, package)), &remote_dir);
	remote_dir = remote_dir.strip_edges();
	if (err != OK || remote_dir.is_empty()) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), vformat(TTR("The Godot runtime \"%s\" is not found on the device."), runtime));
		return err != OK ? err : ERR_FILE_NOT_FOUND;
	}

	ep.step(TTR("Exporting project..."), 2);
	const String pck_path = EditorPaths::get_singleton()->get_temp_dir().path_join(package + ".pck");
	{
		// Export plugins need the preset set while the pack is saved.
		ExportNotifier notifier(*this, p_preset, true, pck_path, p_debug_flags);
		err = save_pack(p_preset, true, pck_path);
	}
	if (err != OK) {
		return err;
	}

	ep.step(TTR("Uploading project..."), 3);
	String remote_pck = remote_dir.path_join(package + ".pck");
	err = ssh_push_to_remote(host, port, extra_args, pck_path, remote_pck);
	DirAccess::remove_file_or_error(pck_path);
	if (err != OK) {
		return err;
	}

	ep.step(TTR("Starting project..."), 4);
	String cmd_args = String(" ").join(gen_export_flags(p_debug_flags));
	err = ssh_run_on_remote_no_wait(host, port, extra_args, vformat("\"%s\" --main-pack \"%s\" %s", runtime, remote_pck, cmd_args), &ssh_pid);
	if (err != OK) {
		return err;
	}

	cleanup_command.host = host;
	cleanup_command.port = port;
	cleanup_command.ssh_args = extra_args;
	cleanup_command.cmd_args = vformat("pkill -f \"%s\"; rm -rf \"%s\"", remote_pck, remote_dir);

	return OK;
}

void EditorExportPlatformAuroraOS::initialize() {
	if (EditorNode::get_singleton()) {
		Ref<Image> img = memnew(Image);
		const bool upsample = !Math::is_equal_approx(Math::round(EDSCALE), EDSCALE);

		ImageLoaderSVG::create_image_from_string(img, _auroraos_logo_svg, EDSCALE, upsample, false);
		set_logo(ImageTexture::create_from_image(img));

		// The logo is drawn at 32 pixels, run icons are 16.
		ImageLoaderSVG::create_image_from_string(img, _auroraos_logo_svg, EDSCALE * 0.5, upsample, false);
		run_icon = ImageTexture::create_from_image(img);

		Ref<Theme> theme = EditorNode::get_singleton()->get_editor_theme();
		if (theme.is_valid()) {
			stop_icon = theme->get_icon(SNAME("Stop"), EditorStringName(EditorIcons));
		}
	}
}
