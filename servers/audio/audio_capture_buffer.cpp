/**************************************************************************/
/*  audio_capture_buffer.cpp                                              */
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

#include "audio_capture_buffer.h"

void AudioCaptureBuffer::begin_block(uint64_t p_mix_count, int p_frames) {
	if (last_mix_count == p_mix_count) {
		return;
	}

	last_mix_count = p_mix_count;
	block_start = published_frame.get();
	block_length = MIN(p_frames, frames.size());
	for (int i = 0; i < block_length; i++) {
		const int index = (block_start + i) % frames.size();
		frames.write[index] = AudioFrame(0, 0);
	}
}

void AudioCaptureBuffer::add_frames(const AudioFrame *p_frames, int p_frame_count, float p_gain) {
	const int frames_to_add = MIN(p_frame_count, block_length);
	for (int i = 0; i < frames_to_add; i++) {
		const float mono = (p_frames[i].left + p_frames[i].right) * 0.5f * p_gain;
		const int index = (block_start + i) % frames.size();
		frames.write[index] += AudioFrame(mono, mono);
	}
}

void AudioCaptureBuffer::end_block(uint64_t p_mix_count) {
	if (last_mix_count == p_mix_count) {
		published_frame.set(block_start + block_length);
	}
}

uint64_t AudioCaptureBuffer::get_published_frame() const {
	return published_frame.get();
}

AudioFrame AudioCaptureBuffer::read_frame(uint64_t &r_frame) const {
	const uint64_t published = published_frame.get();
	if (r_frame >= published) {
		return AudioFrame(0, 0);
	}

	const uint64_t earliest_frame = published > (uint64_t)frames.size() ? published - frames.size() : 0;
	if (r_frame < earliest_frame) {
		r_frame = earliest_frame;
	}

	const int index = r_frame++ % frames.size();
	return frames[index];
}

AudioCaptureBuffer::AudioCaptureBuffer(uint32_t p_capacity) {
	frames.resize(MAX(1U, p_capacity));
	frames.fill(AudioFrame(0, 0));
}
