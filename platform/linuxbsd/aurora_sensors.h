/**************************************************************************/
/*  aurora_sensors.h                                                      */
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

#if defined(AURORAOS_ENABLED) && defined(DBUS_ENABLED)

#include "core/math/vector3.h"

#include <cstdint>

struct sensorfw_async;

// Accelerometer and gyroscope of sensorfwd for the Input singleton. Values are
// rotated from the axes of the device to the axes of the content on screen.
class AuroraSensors {
	sensorfw_async *accelerometer = nullptr;
	sensorfw_async *gyroscope = nullptr;

	bool accelerometer_enabled = false;
	bool gravity_enabled = false;
	bool gyroscope_enabled = false;

	Vector3 last_accelerometer;
	Vector3 last_gyroscope;
	Vector3 gravity;
	uint64_t last_accelerometer_us = 0;
	bool has_accelerometer = false;
	bool has_gyroscope = false;

	static void _accelerometer_sample(void *p_user_data, uint64_t p_timestamp_us, float p_x, float p_y, float p_z);
	static void _gyroscope_sample(void *p_user_data, uint64_t p_timestamp_us, float p_x, float p_y, float p_z);

public:
	// Call once per frame. p_transform is the buffer transform of the content.
	void update(bool p_active, int p_transform);

	AuroraSensors();
	~AuroraSensors();
};

#endif // AURORAOS_ENABLED && DBUS_ENABLED
