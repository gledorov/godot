/**************************************************************************/
/*  test_audio_capture_buffer.cpp                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/**************************************************************************/
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to   */
/* the following conditions:                                              */
/**************************************************************************/
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_audio_capture_buffer)

#include "servers/audio/audio_capture_buffer.h"
#include "servers/audio/audio_server.h"

TEST_CASE("[Audio][AudioCaptureBuffer] mixes to mono and supports independent readers") {
	Ref<AudioCaptureBuffer> capture = memnew(AudioCaptureBuffer(8));
	const AudioFrame source_frames[2] = {
		AudioFrame(1.0f, -1.0f),
		AudioFrame(0.5f, 0.5f),
	};

	capture->begin_block(1, 2);
	capture->add_frames(source_frames, 2, 0.5f);
	capture->end_block(1);

	uint64_t first_reader = 0;
	uint64_t second_reader = 0;

	AudioFrame frame = capture->read_frame(first_reader);
	CHECK(frame.left == doctest::Approx(0.0f));
	CHECK(frame.right == doctest::Approx(0.0f));
	frame = capture->read_frame(first_reader);
	CHECK(frame.left == doctest::Approx(0.25f));
	CHECK(frame.right == doctest::Approx(0.25f));

	frame = capture->read_frame(second_reader);
	CHECK(frame.left == doctest::Approx(0.0f));
	CHECK(frame.right == doctest::Approx(0.0f));
	frame = capture->read_frame(second_reader);
	CHECK(frame.left == doctest::Approx(0.25f));
	CHECK(frame.right == doctest::Approx(0.25f));
}

TEST_CASE("[Audio][AudioCaptureBuffer] advances slow readers past overwritten frames") {
	Ref<AudioCaptureBuffer> capture = memnew(AudioCaptureBuffer(2));
	const AudioFrame first_block[2] = { AudioFrame(0.1f, 0.1f), AudioFrame(0.2f, 0.2f) };
	const AudioFrame second_block[2] = { AudioFrame(0.3f, 0.3f), AudioFrame(0.4f, 0.4f) };

	capture->begin_block(1, 2);
	capture->add_frames(first_block, 2, 1.0f);
	capture->end_block(1);
	capture->begin_block(2, 2);
	capture->add_frames(second_block, 2, 1.0f);
	capture->end_block(2);

	uint64_t slow_reader = 0;
	CHECK(capture->read_frame(slow_reader).left == doctest::Approx(0.3f));
	CHECK(capture->read_frame(slow_reader).left == doctest::Approx(0.4f));
}

TEST_CASE("[Audio][AudioServer] capture uses 2D source distance and attenuation") {
	AudioServerCaptureInfo capture_info;
	capture_info.dimension = 2;
	capture_info.max_distance = 5.0f;
	capture_info.attenuation = 1.0f;

	CHECK(capture_info.get_gain(Vector3(2.5f, 0.0f, 0.0f)) == doctest::Approx(0.5f));
	CHECK(capture_info.get_gain(Vector3(5.0f, 0.0f, 0.0f)) == doctest::Approx(0.0f));
	CHECK(capture_info.get_gain(Vector3(5.1f, 0.0f, 0.0f)) == doctest::Approx(0.0f));
}

TEST_CASE("[Audio][AudioServer] capture uses 3D source distance and emission angle") {
	AudioServerCaptureInfo capture_info;
	capture_info.dimension = 3;
	capture_info.attenuation_model = 3;
	capture_info.max_distance = 5.0f;
	capture_info.emission_angle_enabled = true;
	capture_info.emission_angle = 45.0f;
	capture_info.emission_angle_filter_attenuation_db = -20.0f;
	capture_info.direction = Vector3(0.0f, 0.0f, 1.0f);

	CHECK(capture_info.get_gain(Vector3(0.0f, 0.0f, 2.5f)) == doctest::Approx(0.5f));
	CHECK(capture_info.get_gain(Vector3(0.0f, 0.0f, -2.5f)) == doctest::Approx(0.05f));
	CHECK(capture_info.get_gain(Vector3(0.0f, 0.0f, 5.0f)) == doctest::Approx(0.0f));
}

TEST_CASE("[Audio][AudioServer] capture feedback is configurable per stream") {
	AudioServerCaptureInfo capture_info;
	capture_info.stream_id = 1;

	CHECK_FALSE(capture_info.can_be_captured_by(1));
	CHECK(capture_info.can_be_captured_by(2));

	capture_info.allow_feedback = true;
	CHECK(capture_info.can_be_captured_by(1));
}
