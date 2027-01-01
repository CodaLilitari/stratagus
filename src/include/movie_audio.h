// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifdef USE_VORBIS

#include <ogg/ogg.h>

#include <cstring>
#include <memory>
#include <vector>

namespace cinematic
{

// The bundled Vorbis decoder expects an audio-only Ogg file. A Theora
// cinematic interleaves independent logical streams. Preserve the Vorbis
// pages verbatim, including the original packet times, sequence and CRC.
template <class Read>
std::vector<unsigned char> VorbisPages(Read read)
{
	ogg_sync_state sync{};
	ogg_sync_init(&sync);
	std::unique_ptr<ogg_sync_state, decltype(&ogg_sync_clear)> cleanup{&sync, ogg_sync_clear};
	ogg_page page{};
	bool found = false;
	int serial = 0;
	std::vector<unsigned char> audio;
	for (;;) {
		const int result = ogg_sync_pageout(&sync, &page);
		if (result < 0) return {};
		if (!result) {
			constexpr int Chunk = 32768;
			auto *buffer = ogg_sync_buffer(&sync, Chunk);
			if (!buffer) return {};
			const auto count = read(buffer, Chunk);
			if (count <= 0 || ogg_sync_wrote(&sync, count)) return {};
			continue;
		}
		if (!found && ogg_page_bos(&page) && page.body_len >= 7 && !std::memcmp(page.body, "\x01vorbis", 7)) {
			serial = ogg_page_serialno(&page);
			found = true;
		}
		if (!found || ogg_page_serialno(&page) != serial) continue;
		if (audio.size() + page.header_len + page.body_len > 64 * 1024 * 1024) return {};
		audio.insert(audio.end(), page.header, page.header + page.header_len);
		audio.insert(audio.end(), page.body, page.body + page.body_len);
		if (ogg_page_eos(&page)) return audio;
	}
}

} // namespace cinematic

#endif
