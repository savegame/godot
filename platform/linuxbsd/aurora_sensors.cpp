/**************************************************************************/
/*  aurora_sensors.cpp                                                    */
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


#include "aurora_sensors.h"

#if defined(AURORAOS_ENABLED) && defined(DBUS_ENABLED)

#include "aurora/sensorfw_async.h"

#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/math/math_funcs.h"

// sensorfwd streams the accelerometer in milli-g and the gyroscope in
// milli-degrees per second, along the Android axes of the device.
static constexpr float ACCELEROMETER_SCALE = 0.001f * 9.80665f;
static constexpr float GYROSCOPE_SCALE = 0.001f * (float)Math::PI / 180.0f;
static constexpr int SAMPLE_INTERVAL_MS = 20;
// Time constant of the low-pass filter that separates gravity.
static constexpr float GRAVITY_FILTER_SEC = 0.1f;

// Same mapping from device to content axes as Android does with the display rotation.
static Vector3 _to_content(const Vector3 &p_value, int p_transform) {
	switch (p_transform & 3) {
		case 1:
			return Vector3(p_value.y, -p_value.x, p_value.z);
		case 2:
			return Vector3(-p_value.x, -p_value.y, p_value.z);
		case 3:
			return Vector3(-p_value.y, p_value.x, p_value.z);
		default:
			return p_value;
	}
}

void AuroraSensors::_accelerometer_sample(void *p_user_data, uint64_t p_timestamp_us, float p_x, float p_y, float p_z) {
	AuroraSensors *self = static_cast<AuroraSensors *>(p_user_data);
	Vector3 value = Vector3(p_x, p_y, p_z) * ACCELEROMETER_SCALE;

	if (!self->has_accelerometer) {
		self->gravity = value;
	} else {
		float dt = (p_timestamp_us - self->last_accelerometer_us) / 1000000.0f;
		float alpha = CLAMP(dt / (GRAVITY_FILTER_SEC + dt), 0.0f, 1.0f);
		self->gravity = self->gravity.lerp(value, alpha);
	}
	self->last_accelerometer = value;
	self->last_accelerometer_us = p_timestamp_us;
	self->has_accelerometer = true;
}

void AuroraSensors::_gyroscope_sample(void *p_user_data, uint64_t p_timestamp_us, float p_x, float p_y, float p_z) {
	AuroraSensors *self = static_cast<AuroraSensors *>(p_user_data);
	self->last_gyroscope = Vector3(p_x, p_y, p_z) * GYROSCOPE_SCALE;
	self->has_gyroscope = true;
}

void AuroraSensors::update(bool p_active, int p_transform) {
	Input *input = Input::get_singleton();

	if (accelerometer) {
		sensorfw_async_set_wanted(accelerometer, p_active);
		uint64_t previous_us = last_accelerometer_us;
		sensorfw_async_pump(accelerometer, _accelerometer_sample, this);
		if (has_accelerometer && last_accelerometer_us != previous_us) {
			// Godot expects the opposite sign of the Android reaction force, as on Android.
			if (accelerometer_enabled) {
				input->set_accelerometer(-_to_content(last_accelerometer, p_transform));
			}
			if (gravity_enabled) {
				input->set_gravity(-_to_content(gravity, p_transform));
			}
		}
	}

	if (gyroscope) {
		sensorfw_async_set_wanted(gyroscope, p_active);
		has_gyroscope = false;
		sensorfw_async_pump(gyroscope, _gyroscope_sample, this);
		if (has_gyroscope) {
			input->set_gyroscope(_to_content(last_gyroscope, p_transform));
		}
	}
}

AuroraSensors::AuroraSensors() {
	accelerometer_enabled = GLOBAL_GET("input_devices/sensors/enable_accelerometer");
	gravity_enabled = GLOBAL_GET("input_devices/sensors/enable_gravity");
	gyroscope_enabled = GLOBAL_GET("input_devices/sensors/enable_gyroscope");

	if (accelerometer_enabled || gravity_enabled) {
		accelerometer = sensorfw_async_create(SENSORFW_ASYNC_ACCELEROMETER);
		if (accelerometer) {
			sensorfw_async_set_interval_ms(accelerometer, SAMPLE_INTERVAL_MS);
		}
	}
	if (gyroscope_enabled) {
		gyroscope = sensorfw_async_create(SENSORFW_ASYNC_GYROSCOPE);
		if (gyroscope) {
			sensorfw_async_set_interval_ms(gyroscope, SAMPLE_INTERVAL_MS);
		}
	}
}

AuroraSensors::~AuroraSensors() {
	if (accelerometer) {
		sensorfw_async_destroy(accelerometer);
	}
	if (gyroscope) {
		sensorfw_async_destroy(gyroscope);
	}
}

#endif // AURORAOS_ENABLED && DBUS_ENABLED
