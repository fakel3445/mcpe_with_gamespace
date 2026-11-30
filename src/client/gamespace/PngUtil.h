#ifndef NET_MINECRAFT_CLIENT_GAMESPACE__PngUtil_H__
#define NET_MINECRAFT_CLIENT_GAMESPACE__PngUtil_H__
// PNG encode / re-compress through the same libpng that already loads the textures.
// Everything goes through memory callbacks (no FILE* crosses the libpng DLL boundary).
#include <png.h>
#include <string>
#include <vector>
#include <cstring>

namespace pngutil {

struct MemSrc { const unsigned char* p; size_t n, pos; };

static void readCb(png_structp png, png_bytep d, png_size_t len) {
	MemSrc* m = (MemSrc*)png_get_io_ptr(png);
	if (m->pos + len > m->n) { memset(d, 0, len); return; }
	memcpy(d, m->p + m->pos, len);
	m->pos += len;
}
static void writeCb(png_structp png, png_bytep d, png_size_t len) {
	((std::string*)png_get_io_ptr(png))->append((const char*)d, len);
}
static void flushCb(png_structp) {}

// 8 bit RGB, w*h*3 bytes, top row first
inline bool encodeRgb(const unsigned char* rgb, int w, int h, std::string& out) {
	out.clear();
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	if (!png) return false;
	png_infop info = png_create_info_struct(png);
	if (!info) { png_destroy_write_struct(&png, NULL); return false; }
	png_set_write_fn(png, &out, writeCb, flushCb);
	png_set_compression_level(png, 6);
	png_set_IHDR(png, info, w, h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_write_info(png, info);
	std::vector<png_bytep> rows((size_t)h);
	for (int y = 0; y < h; ++y) rows[(size_t)y] = (png_bytep)(rgb + (size_t)y * w * 3);
	png_write_image(png, &rows[0]);
	png_write_end(png, NULL);
	png_destroy_write_struct(&png, &info);
	return true;
}

// Decodes a PNG and writes it again with real compression (old screenshots were stored uncompressed)
inline bool recompress(const std::string& in, std::string& out) {
	if (in.size() < 33 || memcmp(in.data(), "\x89PNG", 4) != 0) return false;
	MemSrc src; src.p = (const unsigned char*)in.data(); src.n = in.size(); src.pos = 0;
	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	if (!png) return false;
	png_infop info = png_create_info_struct(png);
	if (!info) { png_destroy_read_struct(&png, NULL, NULL); return false; }
	png_set_read_fn(png, &src, readCb);
	png_read_info(png, info);
	int w = (int)png_get_image_width(png, info), h = (int)png_get_image_height(png, info);
	int bit = png_get_bit_depth(png, info), ct = png_get_color_type(png, info);
	if (w <= 0 || h <= 0 || (size_t)w * h > 40u * 1000 * 1000) { png_destroy_read_struct(&png, &info, NULL); return false; }
	if (bit == 16) png_set_strip_16(png);
	if (ct == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
	if (ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
	if (bit < 8 && ct == PNG_COLOR_TYPE_GRAY) png_set_expand_gray_1_2_4_to_8(png);
	if (ct & PNG_COLOR_MASK_ALPHA) png_set_strip_alpha(png);
	png_read_update_info(png, info);
	if ((int)png_get_rowbytes(png, info) != w * 3) { png_destroy_read_struct(&png, &info, NULL); return false; }
	std::vector<unsigned char> buf((size_t)w * h * 3);
	std::vector<png_bytep> rows((size_t)h);
	for (int y = 0; y < h; ++y) rows[(size_t)y] = &buf[(size_t)y * w * 3];
	png_read_image(png, &rows[0]);
	png_destroy_read_struct(&png, &info, NULL);
	return encodeRgb(&buf[0], w, h, out);
}

} // namespace pngutil
#endif
