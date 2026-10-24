/**************************************************************************/
/*  aurora_keyboard.cpp                                                   */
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


#include "aurora_keyboard.h"

#ifdef AURORAOS_ENABLED

#include "aurora/maliit_client.h"

#include "core/input/input.h"
#include "core/input/input_event.h"

static Key _qt_key_to_godot(int p_qt_key) {
	switch (p_qt_key) {
		case 0x01000000:
			return Key::ESCAPE;
		case 0x01000001:
		case 0x01000002: // Backtab.
			return Key::TAB;
		case 0x01000003:
			return Key::BACKSPACE;
		case 0x01000004:
			return Key::ENTER;
		case 0x01000005:
			return Key::KP_ENTER;
		case 0x01000007:
			return Key::KEY_DELETE;
		case 0x01000010:
			return Key::HOME;
		case 0x01000011:
			return Key::END;
		case 0x01000012:
			return Key::LEFT;
		case 0x01000013:
			return Key::UP;
		case 0x01000014:
			return Key::RIGHT;
		case 0x01000015:
			return Key::DOWN;
		case 0x01000016:
			return Key::PAGEUP;
		case 0x01000017:
			return Key::PAGEDOWN;
		default:
			return Key::NONE;
	}
}

static void _send_key(Key p_key, char32_t p_unicode, bool p_pressed, bool p_echo = false) {
	Ref<InputEventKey> ev;
	ev.instantiate();
	ev->set_window_id(DisplayServerEnums::MAIN_WINDOW_ID);
	ev->set_keycode(p_key);
	ev->set_physical_keycode(p_key);
	ev->set_key_label(p_key);
	ev->set_unicode(p_unicode);
	ev->set_pressed(p_pressed);
	ev->set_echo(p_echo);
	Input::get_singleton()->parse_input_event(ev);
}

static void _send_text(const String &p_text) {
	for (int i = 0; i < p_text.length(); i++) {
		_send_key(Key::NONE, p_text[i], true);
		_send_key(Key::NONE, p_text[i], false);
	}
}

void AuroraKeyboard::_commit_string(void *p_user_data, const char *p_utf8, int32_t p_replace_start, int32_t p_replace_length, int32_t p_cursor_pos) {
	_send_text(String::utf8(p_utf8));
}

void AuroraKeyboard::_key_event(void *p_user_data, int p_type, int p_qt_key, int p_qt_modifiers, const char *p_text, bool p_auto_repeat, int32_t p_count) {
	Key key = _qt_key_to_godot(p_qt_key);
	if (key == Key::NONE) {
		if (p_type == MALIIT_KEY_PRESS && p_text) {
			_send_text(String::utf8(p_text));
		}
		return;
	}
	_send_key(key, 0, p_type == MALIIT_KEY_PRESS, p_auto_repeat);
}

void AuroraKeyboard::_visibility(void *p_user_data, bool p_visible) {
	if (!p_visible) {
		static_cast<AuroraKeyboard *>(p_user_data)->area = Rect2i();
	}
}

void AuroraKeyboard::_area_changed(void *p_user_data, int32_t p_x, int32_t p_y, int32_t p_w, int32_t p_h) {
	static_cast<AuroraKeyboard *>(p_user_data)->area = Rect2i(p_x, p_y, p_w, p_h);
}

void AuroraKeyboard::show(DisplayServerEnums::VirtualKeyboardType p_type, int p_orientation_degrees) {
	if (!ready) {
		return;
	}

	maliit_content_type_t content = MALIIT_CONTENT_FREE_TEXT;
	switch (p_type) {
		case DisplayServerEnums::KEYBOARD_TYPE_NUMBER:
		case DisplayServerEnums::KEYBOARD_TYPE_NUMBER_DECIMAL:
			content = MALIIT_CONTENT_NUMBER;
			break;
		case DisplayServerEnums::KEYBOARD_TYPE_PHONE:
			content = MALIIT_CONTENT_PHONE;
			break;
		case DisplayServerEnums::KEYBOARD_TYPE_EMAIL_ADDRESS:
			content = MALIIT_CONTENT_EMAIL;
			break;
		case DisplayServerEnums::KEYBOARD_TYPE_URL:
			content = MALIIT_CONTENT_URL;
			break;
		default:
			break;
	}
	// Prediction would send composing text instead of committed characters.
	maliit_client_set_password_mode(p_type == DisplayServerEnums::KEYBOARD_TYPE_PASSWORD);
	maliit_client_set_content_type(content);
	maliit_client_set_prediction(false);
	maliit_client_set_correction(false);

	maliit_client_set_orientation(p_orientation_degrees);
	maliit_client_focus_in();
	maliit_client_show();
}

void AuroraKeyboard::hide() {
	if (!ready) {
		return;
	}
	maliit_client_hide();
	maliit_client_focus_out();
	area = Rect2i();
}

void AuroraKeyboard::set_orientation(int p_degrees) {
	if (ready) {
		maliit_client_set_orientation(p_degrees);
	}
}

Rect2i AuroraKeyboard::get_area() const {
	return area;
}

void AuroraKeyboard::update() {
	if (ready) {
		maliit_client_pump();
	}
}

AuroraKeyboard::AuroraKeyboard() {
	maliit_callbacks_t callbacks = {};
	callbacks.user_data = this;
	callbacks.commit_string = _commit_string;
	callbacks.key_event = _key_event;
	callbacks.visibility = _visibility;
	callbacks.area_changed = _area_changed;
	ready = maliit_client_init(&callbacks);
	print_verbose(ready ? "Maliit: Connected to the input method server." : "Maliit: Input method server is not available.");
}

AuroraKeyboard::~AuroraKeyboard() {
	if (ready) {
		maliit_client_shutdown();
	}
}

#endif // AURORAOS_ENABLED
