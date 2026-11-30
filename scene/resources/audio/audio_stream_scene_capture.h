/**************************************************************************/
/*  audio_stream_scene_capture.h                                          */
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
/* without limitation, the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to   */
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

#include "scene/resources/audio/audio_stream.h"
#include "servers/audio/audio_capture_buffer.h"

#include <cstdint>

class AudioStreamPlaybackSceneCapture;

class AudioStreamSceneCapture : public AudioStream {
	GDCLASS(AudioStreamSceneCapture, AudioStream);
	friend class AudioStreamPlaybackSceneCapture;

	Ref<AudioCaptureBuffer> capture_buffer;
	float buffer_length = 0.25f;
	bool allow_feedback = false;

	Ref<AudioCaptureBuffer> _ensure_capture_buffer();

protected:
	static void _bind_methods();

public:
	void set_buffer_length(float p_buffer_length);
	float get_buffer_length() const;

	void set_allow_feedback(bool p_allow_feedback);
	bool is_feedback_allowed() const;

	Ref<AudioCaptureBuffer> get_capture_buffer();
	virtual Ref<AudioStreamPlayback> instantiate_playback() override;
	virtual double get_length() const override;
	virtual bool is_monophonic() const override;
};

class AudioStreamPlaybackSceneCapture : public AudioStreamPlaybackResampled {
	GDCLASS(AudioStreamPlaybackSceneCapture, AudioStreamPlaybackResampled);
	friend class AudioStreamSceneCapture;

	Ref<AudioStreamSceneCapture> stream;
	Ref<AudioCaptureBuffer> capture_buffer;
	uint64_t read_frame = 0;
	bool active = false;

protected:
	virtual int _mix_internal(AudioFrame *p_buffer, int p_frames) override;
	virtual float get_stream_sampling_rate() override;
	static void _bind_methods();

public:
	virtual void start(double p_from_pos = 0.0) override;
	virtual void stop() override;
	virtual bool is_playing() const override;
	virtual int get_loop_count() const override;
	virtual double get_playback_position() const override;
	virtual void seek(double p_time) override;
	virtual void tag_used_streams() override;
};
