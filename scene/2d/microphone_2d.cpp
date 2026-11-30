/**************************************************************************/
/*  microphone_2d.cpp                                                     */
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

#include "microphone_2d.h"

#include "core/config/engine.h"
#include "core/object/class_db.h"
#include "scene/resources/world_2d.h"
#include "servers/audio/audio_server.h"

void Microphone2D::_update_capture_source() {
	if (Engine::get_singleton()->is_editor_hint() || !is_inside_tree() || stream.is_null()) {
		if (capture_source) {
			AudioServer::get_singleton()->remove_capture_source(capture_source);
			capture_source = nullptr;
		}
		return;
	}

	Ref<World2D> world = get_world_2d();
	ERR_FAIL_COND(world.is_null());

	const Vector2 global_position = get_global_position();
	const Vector3 capture_position(global_position.x, global_position.y, 0.0f);
	if (capture_source) {
		AudioServer::get_singleton()->update_capture_source(capture_source, capture_position);
	} else {
		capture_source = AudioServer::get_singleton()->add_capture_source(
				stream->get_capture_buffer(), world->get_canvas().get_id(), false, capture_position, static_cast<uint64_t>(stream->get_instance_id()));
	}
}

void Microphone2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_TRANSFORM_CHANGED: {
			_update_capture_source();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_update_capture_source();
		} break;
	}
}

void Microphone2D::set_stream(const Ref<AudioStreamSceneCapture> &p_stream) {
	if (stream == p_stream) {
		return;
	}
	if (capture_source) {
		AudioServer::get_singleton()->remove_capture_source(capture_source);
		capture_source = nullptr;
	}
	stream = p_stream;
	_update_capture_source();
}

Ref<AudioStreamSceneCapture> Microphone2D::get_stream() const {
	return stream;
}

void Microphone2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_stream", "stream"), &Microphone2D::set_stream);
	ClassDB::bind_method(D_METHOD("get_stream"), &Microphone2D::get_stream);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "stream", PROPERTY_HINT_RESOURCE_TYPE, "AudioStreamSceneCapture"), "set_stream", "get_stream");
}

Microphone2D::Microphone2D() {
	set_notify_transform(true);
}

Microphone2D::~Microphone2D() {
	if (capture_source && AudioServer::get_singleton()) {
		AudioServer::get_singleton()->remove_capture_source(capture_source);
	}
}
