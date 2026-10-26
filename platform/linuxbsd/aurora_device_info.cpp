/**************************************************************************/
/*  aurora_device_info.cpp                                                */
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

#include "aurora_device_info.h"

#if defined(AURORAOS_ENABLED) && defined(DBUS_ENABLED)

#include "core/string/print_string.h"
#include "core/variant/variant.h"

#ifdef SOWRAP_ENABLED
#include "dbus-so_wrap.h"
#else
#include <dbus/dbus.h>
#endif

#define DEVICEINFO_SERVICE "ru.omp.deviceinfo"
#define DEVICEINFO_FEATURES_PATH "/ru/omp/deviceinfo/Features"
#define DEVICEINFO_FEATURES_IF "ru.omp.deviceinfo.Features"

static constexpr int CALL_TIMEOUT_MSEC = 1000;

static String _get_string(const char *p_method) {
	DBusError error;
	dbus_error_init(&error);

	DBusConnection *bus = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
	if (dbus_error_is_set(&error)) {
		dbus_error_free(&error);
		return String();
	}
	dbus_connection_set_exit_on_disconnect(bus, false);

	String result;
	DBusMessage *message = dbus_message_new_method_call(DEVICEINFO_SERVICE, DEVICEINFO_FEATURES_PATH, DEVICEINFO_FEATURES_IF, p_method);
	if (message) {
		DBusMessage *reply = dbus_connection_send_with_reply_and_block(bus, message, CALL_TIMEOUT_MSEC, &error);
		dbus_message_unref(message);
		const char *value = nullptr;
		if (reply && dbus_message_get_args(reply, &error, DBUS_TYPE_STRING, &value, DBUS_TYPE_INVALID)) {
			result = String::utf8(value);
		}
		if (reply) {
			dbus_message_unref(reply);
		}
		if (dbus_error_is_set(&error)) {
			print_verbose(vformat("DeviceInfo: %s failed: %s", p_method, String::utf8(error.message)));
			dbus_error_free(&error);
		}
	}
	dbus_connection_unref(bus);
	return result;
}

String AuroraDeviceInfo::get_device_model() {
	return _get_string("getDeviceModel");
}

String AuroraDeviceInfo::get_cpu_model() {
	return _get_string("getCpuModel");
}

#endif // AURORAOS_ENABLED && DBUS_ENABLED
