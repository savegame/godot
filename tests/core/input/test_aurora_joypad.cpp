/**************************************************************************/
/*  test_aurora_joypad.cpp                                                */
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

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_aurora_joypad)

#ifdef AURORAOS_ENABLED

#include "core/input/input.h"
#include "core/input/input_map.h"

namespace TestAuroraJoypad {

static int dispatched_events = 0;

static void record_event(const Ref<InputEvent> &p_event) {
	if (p_event->get_type() == InputEventType::JOY_BUTTON || p_event->get_type() == InputEventType::JOY_MOTION) {
		dispatched_events++;
	}
}

TEST_CASE("[SceneTree][Input][AuroraOS] Suspended gamepads do not dispatch input or retain pressed actions") {
	Input *input = Input::get_singleton();
	InputMap *map = InputMap::get_singleton();
	input->set_ignore_joypad_on_unfocused_application(false);
	input->set_event_dispatch_function(record_event);
	dispatched_events = 0;

	Ref<InputEventJoypadButton> button;
	button.instantiate();
	button->set_button_index(JoyButton::A);
	map->add_action("aurora_joypad_only");
	map->action_add_event("aurora_joypad_only", button);
	map->add_action("aurora_mixed_input");
	map->action_add_event("aurora_mixed_input", button);
	Ref<InputEventKey> key;
	key.instantiate();
	key->set_keycode(Key::SPACE);
	map->action_add_event("aurora_mixed_input", key);

	Dictionary info;
	info["mapping_handled"] = true;
	input->joy_connection_changed(0, true, "AuroraOS test", "", info);
	input->joy_button(0, JoyButton::A, true);
	input->joy_axis(0, JoyAxis::LEFT_X, 0.75f);
	key->set_pressed(true);
	input->parse_input_event(key);
	CHECK(input->is_action_pressed("aurora_joypad_only"));
	CHECK(input->is_action_pressed("aurora_mixed_input"));

	const int before_suspend = dispatched_events;
	input->set_use_accumulated_input(true);
	input->joy_button(0, JoyButton::B, true);
	input->set_joypad_input_suspended(true);
	CHECK(dispatched_events == before_suspend);
	CHECK_FALSE(input->is_joy_button_pressed(0, JoyButton::A));
	CHECK_FALSE(input->is_joy_button_pressed(0, JoyButton::B));
	CHECK(input->get_joy_axis(0, JoyAxis::LEFT_X) == 0.0f);
	CHECK_FALSE(input->is_action_pressed("aurora_joypad_only"));
	CHECK_FALSE(input->is_action_just_pressed("aurora_joypad_only"));
	CHECK(input->is_key_pressed(Key::SPACE));
	CHECK(input->is_action_pressed("aurora_mixed_input"));

	input->joy_button(0, JoyButton::A, true);
	input->joy_axis(0, JoyAxis::LEFT_X, 1.0f);
	input->joy_hat(0, HatMask::UP);
	Ref<InputEventJoypadButton> injected;
	injected.instantiate();
	injected->set_button_index(JoyButton::A);
	injected->set_pressed(true);
	input->parse_input_event(injected);
	input->flush_buffered_events();
	CHECK(dispatched_events == before_suspend);
	CHECK_FALSE(input->is_action_pressed("aurora_joypad_only"));

	Ref<InputEventJoypadButton> pending;
	pending.instantiate();
	pending->set_button_index(JoyButton::A);
	pending->set_pressed(true);
	input->parse_input_event(pending);
	input->set_joypad_input_suspended(false);
	CHECK(dispatched_events == before_suspend);
	input->set_use_accumulated_input(false);
	input->joy_button(0, JoyButton::A, true);
	CHECK(dispatched_events == before_suspend + 1);
	CHECK(input->is_action_pressed("aurora_joypad_only"));
	input->set_joypad_input_suspended(false);
	CHECK(input->is_action_pressed("aurora_joypad_only"));
	input->joy_connection_changed(1, true, "Background connection", "", info);
	input->set_joypad_input_suspended(true);
	CHECK(input->get_connected_joypads().has(1));
	input->joy_connection_changed(1, false, "");
	CHECK_FALSE(input->get_connected_joypads().has(1));
	input->set_joypad_input_suspended(false);
	input->set_event_dispatch_function(nullptr);
}

} // namespace TestAuroraJoypad

#endif // AURORAOS_ENABLED
