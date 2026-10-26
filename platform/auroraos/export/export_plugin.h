/**************************************************************************/
/*  export_plugin.h                                                       */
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

#include "core/os/process_id.h"
#include "editor/editor_node.h"
#include "editor/export/editor_export_platform_pc.h"

class EditorExportPlatformAuroraOS : public EditorExportPlatformPC {
	GDCLASS(EditorExportPlatformAuroraOS, EditorExportPlatformPC);

	struct SSHCleanupCommand {
		String host;
		String port;
		Vector<String> ssh_args;
		String cmd_args;
	};

	Ref<Texture2D> run_icon;
	Ref<Texture2D> stop_icon;

	SSHCleanupCommand cleanup_command;
	ProcessID ssh_pid = 0;
	int menu_options = 0;
	bool running_package = false;

	Vector<String> _get_architectures(const Ref<EditorExportPreset> &p_preset) const;
	String _get_template_path(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_arch) const;
	Error _copy_template(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_arch, const String &p_path);
	Error _export_architecture(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_arch, const String &p_pck_path, const String &p_output_dir, const String &p_release, String &r_rpm_path);

	String _get_org_name(const Ref<EditorExportPreset> &p_preset) const;
	String _get_app_name(const Ref<EditorExportPreset> &p_preset) const;
	String _get_launcher_name(const Ref<EditorExportPreset> &p_preset) const;
	String _get_version(const Ref<EditorExportPreset> &p_preset) const;

	Error _run_sfdk(const String &p_task, const String &p_dir, const Vector<String> &p_args, String *r_output = nullptr);
	String _get_signing_file(const Ref<EditorExportPreset> &p_preset, const String &p_option, const String &p_sdk_file) const;
	Error _sign_package(const Ref<EditorExportPreset> &p_preset, const String &p_dir, const String &p_target, const String &p_rpm_path);
	Error _validate_package(const String &p_dir, const String &p_target, const String &p_rpm_path);

	String _find_runtime_package(const String &p_arch, const String &p_package) const;
	String _get_installed_version(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, const String &p_package) const;
	String _get_device_host() const;
	Error _get_device_arch(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, ExportMessageType p_message_type, const String &p_task, String &r_arch);
	Error _install_package(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, const String &p_rpm_path, const String &p_package, const String &p_version, String &r_output);
	void _install_exported_package(const Ref<EditorExportPreset> &p_preset, const HashMap<String, String> &p_packages);
	bool _check_run_configuration(BitField<EditorExportPlatform::DebugFlags> p_debug_flags);
	Error _run_package(const Ref<EditorExportPreset> &p_preset, BitField<EditorExportPlatform::DebugFlags> p_debug_flags);
	Error _ensure_runtime(const String &p_host, const String &p_port, const Vector<String> &p_ssh_args, const String &p_runtime, EditorProgress &r_ep);
	Error _save_icons(const Ref<EditorExportPreset> &p_preset, const String &p_root, const String &p_package);
	Error _save_desktop_file(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, const String &p_package);
	Error _save_spec(const Ref<EditorExportPreset> &p_preset, const String &p_path, const String &p_package, const String &p_release);

public:
	virtual void get_preset_features(const Ref<EditorExportPreset> &p_preset, List<String> *r_features) const override;
	virtual void get_export_options(List<ExportOption> *r_options) const override;
	virtual List<String> get_binary_extensions(const Ref<EditorExportPreset> &p_preset) const override;
	virtual bool get_export_option_visibility(const EditorExportPreset *p_preset, const String &p_option) const override;
	virtual String get_export_option_warning(const EditorExportPreset *p_preset, const StringName &p_name) const override;
	virtual bool has_valid_export_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error, bool &r_missing_templates, bool p_debug = false) const override;
	virtual bool has_valid_project_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error) const override;
	virtual Error export_project(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, BitField<EditorExportPlatform::DebugFlags> p_flags = 0, bool p_notify = true) override;
	virtual String get_template_file_name(const String &p_target, const String &p_arch) const override;
	virtual HashMap<String, Variant> get_custom_project_settings(const Ref<EditorExportPreset> &p_preset) const override;

	virtual void get_platform_features(List<String> *r_features) const override;

	virtual Ref<Texture2D> get_run_icon() const override;
	virtual bool poll_export() override;
	virtual Ref<Texture2D> get_option_icon(int p_index) const override;
	virtual int get_options_count() const override;
	virtual String get_option_label(int p_index) const override;
	virtual String get_option_tooltip(int p_index) const override;
	virtual bool is_option_runnable(int p_index) const override { return p_index != 2; }
	virtual Error run(const Ref<EditorExportPreset> &p_preset, int p_device, BitField<EditorExportPlatform::DebugFlags> p_debug_flags) override;
	virtual void cleanup() override;

	virtual void initialize() override;
};
