/**************************************************************************/
/*  audio_stream_scene_capture.cpp                                        */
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

#include "audio_stream_scene_capture.h"

#include "core/object/class_db.h"
#include "servers/audio/audio_server.h"

Ref<AudioCaptureBuffer> AudioStreamSceneCapture::_ensure_capture_buffer() {
	if (capture_buffer.is_null()) {
		const float sample_rate = AudioServer::get_singleton()->get_mix_rate();
		const uint32_t capacity = MAX(512U, (uint32_t)(sample_rate * buffer_length));
		capture_buffer = Ref<AudioCaptureBuffer>(memnew(AudioCaptureBuffer(capacity)));
	}
	return capture_buffer;
}

void AudioStreamSceneCapture::set_buffer_length(float p_buffer_length) {
	ERR_FAIL_COND_MSG(!Math::is_finite(p_buffer_length) || p_buffer_length <= 0.0f || p_buffer_length > 10.0f, "Buffer length must be greater than zero and at most 10 seconds.");
	ERR_FAIL_COND_MSG(capture_buffer.is_valid(), "Buffer length cannot be changed after the stream has been initialized.");
	buffer_length = p_buffer_length;
}

float AudioStreamSceneCapture::get_buffer_length() const {
	return buffer_length;
}

void AudioStreamSceneCapture::set_allow_feedback(bool p_allow_feedback) {
	allow_feedback = p_allow_feedback;
}

bool AudioStreamSceneCapture::is_feedback_allowed() const {
	return allow_feedback;
}

Ref<AudioCaptureBuffer> AudioStreamSceneCapture::get_capture_buffer() {
	return _ensure_capture_buffer();
}

Ref<AudioStreamPlayback> AudioStreamSceneCapture::instantiate_playback() {
	Ref<AudioStreamPlaybackSceneCapture> playback;
	playback.instantiate();
	playback->stream = Ref<AudioStreamSceneCapture>(this);
	playback->capture_buffer = _ensure_capture_buffer();
	return playback;
}

double AudioStreamSceneCapture::get_length() const {
	return 0.0;
}

bool AudioStreamSceneCapture::is_monophonic() const {
	return false;
}

void AudioStreamSceneCapture::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_buffer_length", "buffer_length"), &AudioStreamSceneCapture::set_buffer_length);
	ClassDB::bind_method(D_METHOD("get_buffer_length"), &AudioStreamSceneCapture::get_buffer_length);
	ClassDB::bind_method(D_METHOD("set_allow_feedback", "allow_feedback"), &AudioStreamSceneCapture::set_allow_feedback);
	ClassDB::bind_method(D_METHOD("is_feedback_allowed"), &AudioStreamSceneCapture::is_feedback_allowed);

	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "buffer_length", PROPERTY_HINT_RANGE, "0.01,10,0.01,suffix:s"), "set_buffer_length", "get_buffer_length");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "allow_feedback"), "set_allow_feedback", "is_feedback_allowed");
}

int AudioStreamPlaybackSceneCapture::_mix_internal(AudioFrame *p_buffer, int p_frames) {
	for (int i = 0; i < p_frames; i++) {
		p_buffer[i] = active ? capture_buffer->read_frame(read_frame) : AudioFrame(0, 0);
	}
	return p_frames;
}

float AudioStreamPlaybackSceneCapture::get_stream_sampling_rate() {
	return AudioServer::get_singleton()->get_mix_rate();
}

void AudioStreamPlaybackSceneCapture::start(double p_from_pos) {
	read_frame = capture_buffer->get_published_frame();
	active = true;
	begin_resample();
}

void AudioStreamPlaybackSceneCapture::stop() {
	active = false;
}

bool AudioStreamPlaybackSceneCapture::is_playing() const {
	return active;
}

int AudioStreamPlaybackSceneCapture::get_loop_count() const {
	return 0;
}

double AudioStreamPlaybackSceneCapture::get_playback_position() const {
	return 0.0;
}

void AudioStreamPlaybackSceneCapture::seek(double p_time) {
	read_frame = capture_buffer->get_published_frame();
}

void AudioStreamPlaybackSceneCapture::tag_used_streams() {
	stream->tag_used(0.0f);
}

void AudioStreamPlaybackSceneCapture::_bind_methods() {
}
