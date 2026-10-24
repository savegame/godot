/**************************************************************************/
/*  aurora_keyboard.h                                                     */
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

#ifdef AURORAOS_ENABLED

#include "core/math/rect2i.h"
#include "servers/display/display_server_enums.h"

#include <cstdint>

// On-screen keyboard of maliit-server. Text and editing keys it sends become
// key events of the main window.
class AuroraKeyboard {
	bool ready = false;
	Rect2i area;

	static void _commit_string(void *p_user_data, const char *p_utf8, int32_t p_replace_start, int32_t p_replace_length, int32_t p_cursor_pos);
	static void _key_event(void *p_user_data, int p_type, int p_qt_key, int p_qt_modifiers, const char *p_text, bool p_auto_repeat, int32_t p_count);
	static void _visibility(void *p_user_data, bool p_visible);
	static void _area_changed(void *p_user_data, int32_t p_x, int32_t p_y, int32_t p_w, int32_t p_h);

public:
	bool is_ready() const { return ready; }
	void show(DisplayServerEnums::VirtualKeyboardType p_type, int p_orientation_degrees);
	void hide();
	void set_orientation(int p_degrees);
	// Screen area covered by the keyboard, in surface pixels.
	Rect2i get_area() const;

	// Call once per frame.
	void update();

	AuroraKeyboard();
	~AuroraKeyboard();
};

#endif // AURORAOS_ENABLED
