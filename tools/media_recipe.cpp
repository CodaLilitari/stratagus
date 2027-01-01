// SPDX-License-Identifier: GPL-2.0-or-later

#include "media_recipe.h"

#include <SDL3/SDL.h>
#include <png.h>
#ifdef USE_VORBIS
#include <ogg/ogg.h>
#endif
#include <zlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

namespace media
{

using Byte = std::uint8_t;
using Rgba = std::array<Byte, 4>;

template <class Pixel>
static std::vector<Pixel> DoublePixels(const std::vector<Pixel> &src, int width, int height)
{
	if (width <= 0 || height <= 0 || width > 32768 || height > 32768
	    || src.size() != static_cast<std::size_t>(width) * height || src.size() > 32 * 1024 * 1024) {
		throw std::runtime_error("Invalid source image dimensions");
	}
	std::vector<Pixel> out(4 * src.size());
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const auto at = y * width + x;
			const Pixel center = src[at];
			const Pixel up = y ? src[at - width] : center;
			const Pixel down = y + 1 < height ? src[at + width] : center;
			const Pixel left = x ? src[at - 1] : center;
			const Pixel right = x + 1 < width ? src[at + 1] : center;
			const auto i = 4 * y * width + 2 * x;
			const auto j = i + width * 2;
			// Scale2x works on equality. Indexed sheets retain their team and
			// animation indices, even when two palette entries look identical.
			const bool corner = up != down && left != right;
			out[i] = corner && left == up ? left : center;
			out[i + 1] = corner && up == right ? right : center;
			out[j] = corner && left == down ? left : center;
			out[j + 1] = corner && down == right ? right : center;
		}
	}
	return out;
}

std::vector<Byte> Scale2x(const std::vector<Byte> &src, int width, int height)
{
	return DoublePixels(src, width, height);
}

static std::vector<Byte> Read(const fs::path &path)
{
	const auto bytes = fs::file_size(path);
	if (!bytes || bytes > 128 * 1024 * 1024) throw std::runtime_error("Unexpected input size");
	std::vector<Byte> content(static_cast<std::size_t>(bytes));
	std::ifstream in(path, std::ios::binary);
	if (!in.read(reinterpret_cast<char *>(content.data()), content.size())) {
		throw std::runtime_error("Cannot read " + path.u8string());
	}
	return content;
}

static void Write(const fs::path &path, const std::vector<Byte> &bytes)
{
	std::ofstream out(path, std::ios::binary);
	out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
	out.close();
	if (!out) throw std::runtime_error("Cannot write " + path.u8string());
}

struct Png
{
	png_image image{};
	Png() { image.version = PNG_IMAGE_VERSION; }
	~Png() { png_image_free(&image); }
};

void DoubleImage(const fs::path &source, const fs::path &out)
{
	const auto encoded = Read(source);
	Png png;
	auto &img = png.image;
	if (!png_image_begin_read_from_memory(&img, encoded.data(), encoded.size())) {
		throw std::runtime_error(img.message);
	}
	if (!img.width || !img.height || img.width > 32768 || img.height > 32768
	    || img.width * img.height > 32 * 1024 * 1024) {
		throw std::runtime_error("Unsupported PNG dimensions");
	}
	const bool indexed = (img.format & PNG_FORMAT_FLAG_COLORMAP) != 0;
	std::array<Rgba, 256> palette{};
	std::vector<Byte> indices;
	std::vector<Rgba> pixels;
	const auto count = img.width * img.height;
	if (indexed) {
		img.format = PNG_FORMAT_RGBA_COLORMAP;
		indices.resize(count);
		if (!png_image_finish_read(&img, nullptr, indices.data(), 0, palette.data())) {
			throw std::runtime_error(img.message);
		}
		indices = Scale2x(indices, img.width, img.height);
	} else {
		img.format = PNG_FORMAT_RGBA;
		pixels.resize(count);
		if (!png_image_finish_read(&img, nullptr, pixels.data(), 0, nullptr)) {
			throw std::runtime_error(img.message);
		}
		pixels = DoublePixels(pixels, img.width, img.height);
	}
	img.width *= 2;
	img.height *= 2;
	const void *buf = indexed ? static_cast<void *>(indices.data()) : static_cast<void *>(pixels.data());
	const void *map = indexed ? palette.data() : nullptr;
	png_alloc_size_t size = 0;
	if (!png_image_write_to_memory(&img, nullptr, &size, 0, buf, 0, map)) {
		throw std::runtime_error(img.message);
	}
	std::vector<Byte> result(size);
	if (!png_image_write_to_memory(&img, result.data(), &size, 0, buf, 0, map)) {
		throw std::runtime_error(img.message);
	}
	result.resize(size);
	Write(out, result);
}

// 128-tap Blackman-windowed sinc, evaluated at the exact rational source
// phase. Identical weights for both channels preserve stereo placement.
std::vector<std::int16_t> Resample(const std::vector<float> &input, int rate, int channels)
{
	if (rate < 4000 || rate > 192000 || channels < 1 || channels > 2
	    || input.empty() || input.size() % channels || input.size() > 32 * 1024 * 1024) {
		throw std::runtime_error("Expected a mono or stereo sound effect");
	}
	constexpr double Pi = 3.14159265358979323846;
	constexpr int Radius = 64;
	const int divisor = std::gcd(rate, Rate);
	const int phases = Rate / divisor;
	const auto inputFrames = static_cast<int>(input.size() / channels);
	const auto frames = (static_cast<std::int64_t>(inputFrames) * Rate + rate / 2) / rate;
	if (frames < 1 || frames * channels > 64 * 1024 * 1024) {
		throw std::runtime_error("Invalid converted sample length");
	}
	const double bandwidth = std::min(1.0, static_cast<double>(Rate) / rate);
	std::vector<std::array<double, 2 * Radius>> kernel(phases);
	for (int phase = 0; phase < phases; ++phase) {
		double sum = 0;
		for (int k = 0; k < 2 * Radius; ++k) {
			const double x = k + 1 - Radius - static_cast<double>(phase) / phases;
			const double t = Pi * x / Radius;
			const double window = 0.42 + 0.5 * std::cos(t) + 0.08 * std::cos(2 * t);
			const double sinc = x == 0 ? bandwidth : std::sin(Pi * x * bandwidth) / (Pi * x);
			kernel[phase][k] = window * sinc;
			sum += kernel[phase][k];
		}
		for (double &v : kernel[phase]) v /= sum;
	}

	std::vector<float> samples(static_cast<std::size_t>(frames * channels));
	double peak = 1.0;
	for (std::int64_t i = 0; i < frames; ++i) {
		const auto center = static_cast<int>(i * rate / Rate);
		const auto &weights = kernel[i * rate % Rate / divisor];
		for (int c = 0; c < channels; ++c) {
			double sum = 0;
			for (int j = 0; j < 2 * Radius; ++j) {
				const int pos = std::clamp(center + j + 1 - Radius, 0, inputFrames - 1);
				sum += input[pos * channels + c] * weights[j];
			}
			if (!std::isfinite(sum)) throw std::runtime_error("Invalid input sample");
			peak = std::max(peak, std::abs(sum));
			samples[i * channels + c] = static_cast<float>(sum);
		}
	}
	// Attenuate overshoots, without making quiet recordings louder.
	std::vector<std::int16_t> out(samples.size());
	std::transform(samples.begin(), samples.end(), out.begin(), [peak](float value) {
		return static_cast<std::int16_t>(std::lround(32767.0 * value / peak));
	});
	return out;
}

static std::vector<Byte> Uncompress(std::vector<Byte> &bytes)
{
	z_stream stream{};
	stream.next_in = bytes.data();
	stream.avail_in = static_cast<uInt>(bytes.size());
	if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) throw std::runtime_error("Cannot start gzip reader");
	std::unique_ptr<z_stream, decltype(&inflateEnd)> cleanup{&stream, inflateEnd};
	std::vector<Byte> out;
	std::array<Byte, 32768> chunk;
	for (;;) {
		stream.next_out = chunk.data();
		stream.avail_out = static_cast<uInt>(chunk.size());
		const int r = inflate(&stream, Z_NO_FLUSH);
		if ((r != Z_OK && r != Z_STREAM_END) || out.size() >= 128 * 1024 * 1024) {
			throw std::runtime_error("Bad or oversized gzip sound");
		}
		out.insert(out.end(), chunk.begin(), chunk.end() - stream.avail_out);
		if (r == Z_STREAM_END) {
			if (stream.avail_in) throw std::runtime_error("Trailing data after gzip sound");
			return out;
		}
	}
}

void ConvertSample(const fs::path &source, const fs::path &out)
{
	auto bytes = Read(source);
	if (source.extension() == ".gz") bytes = Uncompress(bytes);
	SDL_AudioSpec spec{};
	Byte *raw = nullptr;
	Uint32 length = 0;
	if (!SDL_LoadWAV_IO(SDL_IOFromConstMem(bytes.data(), bytes.size()), true, &spec, &raw, &length)) {
		throw std::runtime_error(SDL_GetError());
	}
	std::unique_ptr<Byte, decltype(&SDL_free)> decoded{raw, SDL_free};
	if (!length || length > 128 * 1024 * 1024 || spec.channels < 1 || spec.channels > 2) {
		throw std::runtime_error("Unsupported sound size or channel count");
	}
	SDL_AudioSpec pcm{SDL_AUDIO_F32, spec.channels, spec.freq};
	Byte *floats = nullptr;
	int count = 0;
	if (!SDL_ConvertAudioSamples(&spec, raw, static_cast<int>(length), &pcm, &floats, &count)) {
		throw std::runtime_error(SDL_GetError());
	}
	std::unique_ptr<Byte, decltype(&SDL_free)> converted{floats, SDL_free};
	std::vector<float> samples(count / sizeof(float));
	if (!count || count % sizeof(float)) throw std::runtime_error("Incomplete WAV");
	std::memcpy(samples.data(), floats, count);
	auto wave = Resample(samples, spec.freq, spec.channels);

	std::vector<Byte> dst;
	dst.reserve(44 + wave.size() * 2);
	const auto write16 = [&dst](unsigned n) {
		dst.push_back(static_cast<Byte>(n));
		dst.push_back(static_cast<Byte>(n >> 8));
	};
	const auto write32 = [write16](unsigned n) {
		write16(n);
		write16(n >> 16);
	};
	const unsigned size = static_cast<unsigned>(wave.size() * 2);
	dst.insert(dst.end(), {'R', 'I', 'F', 'F'});
	write32(36 + size);
	dst.insert(dst.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
	write32(16);
	write16(1);
	write16(spec.channels);
	write32(Rate);
	write32(Rate * spec.channels * 2);
	write16(spec.channels * 2);
	write16(16);
	dst.insert(dst.end(), {'d', 'a', 't', 'a'});
	write32(size);
	for (const auto value : wave) write16(static_cast<std::uint16_t>(value));
	Write(out, dst);
}

#ifdef USE_VORBIS
struct Timeline {
	std::uint32_t numerator = 0;
	std::uint32_t denominator = 0;
	int frames = 0;
};

// Empty Theora packets mean "hold this frame". FFmpeg can drop those
// packets, including a final hold with no subsequent picture timestamp.
// Count complete packets on the video stream, including zero-length ones.
static Timeline ReadTimeline(const fs::path &path)
{
	std::ifstream input(path, std::ios::binary);
	ogg_sync_state sync{};
	ogg_sync_init(&sync);
	std::unique_ptr<ogg_sync_state, decltype(&ogg_sync_clear)> cleanup{&sync, ogg_sync_clear};
	ogg_page page{};
	int serial = 0;
	bool video = false;
	Timeline result;
	for (;;) {
		const int status = ogg_sync_pageout(&sync, &page);
		if (status < 0) throw std::runtime_error("Invalid Ogg page");
		if (!status) {
			constexpr int Chunk = 8192;
			char *buffer = ogg_sync_buffer(&sync, Chunk);
			if (!buffer) throw std::runtime_error("Cannot read Ogg stream");
			input.read(buffer, Chunk);
			if (!input.gcount()) break;
			if (ogg_sync_wrote(&sync, static_cast<long>(input.gcount()))) {
				throw std::runtime_error("Cannot buffer Ogg page");
			}
			continue;
		}
		if (ogg_page_bos(&page) && page.body_len >= 42 && !std::memcmp(page.body, "\x80theora", 7)) {
			if (video) throw std::runtime_error("Expected a single Theora stream");
			video = true;
			serial = ogg_page_serialno(&page);
			const auto field = [&page](int offset) {
				std::uint32_t value = 0;
				for (int i = 0; i < 4; ++i) value = (value << 8) + page.body[offset + i];
				return value;
			};
			result.numerator = field(22);
			result.denominator = field(26);
			result.frames = -3; // identification, comment, setup
		}
		if (video && ogg_page_serialno(&page) == serial) {
			result.frames += ogg_page_packets(&page);
			if (result.frames > 1000000) throw std::runtime_error("Expected a game cinematic");
			if (ogg_page_eos(&page)) break;
		}
	}
	if (!result.numerator || !result.denominator || result.frames <= 0) {
		throw std::runtime_error("Missing Theora frame rate or pictures");
	}
	return result;
}

void DoubleVideo(const fs::path &source, const fs::path &out, const fs::path &ffmpeg)
{
	// Run an explicitly selected local FFmpeg without a shell. The audio
	// packets and cadence are carried through unchanged.
	const auto timeline = ReadTimeline(source);
	const auto frames = std::to_string(timeline.frames);
	const auto rate = std::to_string(timeline.numerator) + "/" + std::to_string(timeline.denominator);
	// Emit the source cadence in the filter itself. This works with both
	// older FFmpeg and versions that removed the global -vsync switch.
	const auto filter = "fps=" + rate + ":start_time=0,tpad=stop_mode=clone:stop=" + frames
	                    + ",trim=end_frame=" + frames + ",scale=iw*2:ih*2:flags=lanczos";
	const auto executable = ffmpeg.u8string();
	const auto input = source.u8string();
	const auto target = out.u8string();
	const auto encode = [&](const char *group) {
		const char *args[] = {
			executable.c_str(), "-nostdin", "-n", "-hide_banner", "-loglevel", "error",
			"-protocol_whitelist", "file", "-threads", "1", "-i", input.c_str(),
			"-map", "0:v:0", "-map", "0:a:0?", "-map_metadata", "-1",
			"-filter_threads", "1", "-vf", filter.c_str(),
			"-pix_fmt", "yuv420p", "-c:v", "libtheora", "-q:v", "9", "-g", group,
			"-threads", "1", "-c:a", "copy", "-f", "ogg", target.c_str(), nullptr
		};
		std::unique_ptr<SDL_Process, decltype(&SDL_DestroyProcess)> process{SDL_CreateProcess(args, false),
		                                                                  SDL_DestroyProcess};
		int status = -1;
		if (!process || !SDL_WaitProcess(process.get(), true, &status) || status != 0) {
			throw std::runtime_error("FFmpeg could not encode " + source.filename().u8string()
			                         + " with libtheora (exit " + std::to_string(status) + ")");
		}
		const auto encoded = ReadTimeline(out);
		return encoded.frames == timeline.frames
		       && std::uint64_t(encoded.numerator) * timeline.denominator
		              == std::uint64_t(timeline.numerator) * encoded.denominator;
	};
	// A final identical picture can still be omitted by some versions
	// of libtheora. Retry that clip alone with independently coded frames.
	if (!encode("64")) {
		if (!fs::remove(out) || !encode("1")) {
			throw std::runtime_error("Converted movie changed its cadence or frame count");
		}
	}
}
#else
void DoubleVideo(const fs::path &, const fs::path &, const fs::path &)
{
	throw std::runtime_error("Use a build with Ogg/Vorbis support to convert movies");
}
#endif

} // namespace media
