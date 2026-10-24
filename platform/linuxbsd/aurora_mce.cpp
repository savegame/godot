/**************************************************************************/
/*  aurora_mce.cpp                                                        */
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


#include "aurora_mce.h"

#if defined(AURORAOS_ENABLED) && defined(DBUS_ENABLED)

#include "core/os/os.h"
#include "core/string/print_string.h"

#ifdef SOWRAP_ENABLED
#include "dbus-so_wrap.h"
#else
#include <dbus/dbus.h>
#endif

#define MCE_SERVICE "com.nokia.mce"
#define MCE_REQUEST_PATH "/com/nokia/mce/request"
#define MCE_REQUEST_IF "com.nokia.mce.request"

static constexpr uint64_t RENEW_INTERVAL_MSEC = 55000;

void AuroraMCE::_send(const char *p_method) {
	DBusMessage *message = dbus_message_new_method_call(MCE_SERVICE, MCE_REQUEST_PATH, MCE_REQUEST_IF, p_method);
	if (!message) {
		return;
	}
	dbus_message_set_no_reply(message, true);
	dbus_connection_send(bus, message, nullptr);
	dbus_connection_flush(bus);
	dbus_message_unref(message);
}

void AuroraMCE::update(bool p_keep_display_on) {
	if (!bus) {
		return;
	}

	uint64_t ticks = OS::get_singleton()->get_ticks_msec();

	if (p_keep_display_on) {
		if (!paused || ticks - last_request_ticks >= RENEW_INTERVAL_MSEC) {
			_send("req_display_blanking_pause");
			paused = true;
			last_request_ticks = ticks;
		}
	} else if (paused) {
		_send("req_display_cancel_blanking_pause");
		paused = false;
	}
}

AuroraMCE::AuroraMCE() {
	DBusError error;
	dbus_error_init(&error);

	bus = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
	if (dbus_error_is_set(&error)) {
		dbus_error_free(&error);
		bus = nullptr;
		print_verbose("MCE: Can't connect to the system bus.");
		return;
	}
	dbus_connection_set_exit_on_disconnect(bus, false);

	if (!dbus_bus_name_has_owner(bus, MCE_SERVICE, &error)) {
		dbus_error_free(&error);
		dbus_connection_unref(bus);
		bus = nullptr;
		print_verbose("MCE: Service is not available, display blanking can't be paused.");
	}
}

AuroraMCE::~AuroraMCE() {
	if (!bus) {
		return;
	}
	update(false);
	dbus_connection_unref(bus);
}

#endif // AURORAOS_ENABLED && DBUS_ENABLED
