/*
 * This file is part of EasyRPG Player.
 *
 * EasyRPG Player is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Player is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Player. If not, see <http://www.gnu.org/licenses/>.
 */


#if defined(HAVE_TREMOR) || defined(HAVE_OGGVORBIS)

// Headers
#include <cassert>
#ifdef HAVE_TREMOR
#include <tremor/ivorbiscodec.h>
#include <tremor/ivorbisfile.h>
#else
#include <vorbis/codec.h>
#include <vorbis/vorbisfile.h>
#endif
#include "audio_decoder.h"
#include "decoder_oggvorbis.h"

OggVorbisDecoder::OggVorbisDecoder() {
	music_type = "ogg";
}

OggVorbisDecoder::~OggVorbisDecoder() {
	if (ovf) {
		ov_clear(ovf);
		delete ovf;
	}
}

bool OggVorbisDecoder::Open(FILE* file) {
	finished = false;

	if (ovf) {
		ov_clear(ovf);
		delete ovf;
	}
	ovf = new OggVorbis_File;

	int res = ov_open(file, ovf, NULL, 0);
	if (res < 0) {
		error_message = "OggVorbis: Error reading file";
		delete ovf;
		fclose(file);
		return false;
	}

	vorbis_info *vi = ov_info(ovf, -1);
	if (!vi) {
		error_message = "OggVorbis: Error getting file information";
		ov_clear(ovf);
		delete ovf;
		return false;
	}

	// (long)ov_pcm_total(ovf, -1)) -> decoded length in samples, maybe useful for ticks later?
	frequency = vi->rate;
	channels = vi->channels;

	return true;
}

bool OggVorbisDecoder::Seek(size_t offset, Origin origin) {
	if (offset == 0 && origin == Origin::Begin) {
		if (ovf) {
			ov_raw_seek(ovf, 0);
		}
		finished = false;
		return true;
	}

	return false;
}

double OggVorbisDecoder::GetTime() const {
#ifdef HAVE_TREMOR
	return ovf ? ov_time_tell(ovf) / 1000.0 : -1;
#else
	return ovf ? ov_time_tell(ovf) : -1;
#endif
}

double OggVorbisDecoder::GetLength() const {
	if (!ovf)
		return -1;
#ifdef HAVE_TREMOR
	ogg_int64_t ms = ov_time_total(ovf, -1);
	return ms < 0 ? -1 : ms / 1000.0;
#else
	double total = ov_time_total(ovf, -1);
	return total < 0 ? -1 : total;
#endif
}

bool OggVorbisDecoder::SeekTime(double seconds) {
	if (!ovf)
		return false;
	if (seconds < 0)
		seconds = 0;
#ifdef HAVE_TREMOR
	if (ov_time_seek(ovf, (ogg_int64_t)(seconds * 1000.0)) != 0)
		return false;
#else
	// Seek by sample so a jump to (or past) the end lands exactly on the end
	ogg_int64_t total = ov_pcm_total(ovf, -1);
	ogg_int64_t pos = (ogg_int64_t)(seconds * frequency);
	if (total >= 0 && pos > total)
		pos = total;
	if (ov_pcm_seek(ovf, pos) != 0)
		return false;
#endif
	finished = false;
	return true;
}

bool OggVorbisDecoder::IsFinished() const {
	if (!ovf)
		return false;

	return finished;
}

void OggVorbisDecoder::GetFormat(int& freq, AudioDecoder::Format& format, int& chans) const {
	freq = frequency;
	format = Format::S16;
	chans = channels;
}

bool OggVorbisDecoder::SetFormat(int freq, AudioDecoder::Format format, int chans) {
	if (freq != frequency || chans != channels || format != Format::S16)
		return false;

	return true;
}

bool OggVorbisDecoder::SetPitch(int pitch) {
	if (pitch != 100) {
		return false;
	}

	return true;
}

int OggVorbisDecoder::FillBuffer(uint8_t* buffer, int length) {
	if (!ovf)
		return -1;

	static int section;
	int read = 0;
	int to_read = length;

	do {
#ifdef HAVE_TREMOR
		read = ov_read(ovf, reinterpret_cast<char*>(buffer + length - to_read), to_read, &section);
#else
		read = ov_read(ovf, reinterpret_cast<char*>(buffer + length - to_read), to_read, 0/*LE*/, 2/*16bit*/, 1/*signed*/, &section);
#endif
		// stop decoding when error or end of file
		if (read <= 0)
			break;

		to_read -= read;
	} while(to_read > 0);

	// end of file
	if (read == 0)
		finished = true;

	// error
	if (read < 0)
		return -1;

	return length - to_read;
}

#endif
