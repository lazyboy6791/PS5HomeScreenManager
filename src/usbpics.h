/* Pictures on USB drives, for folder artwork chosen on the PS5 itself
 * (the PS5 browser can't pick files, so Home Screen Manager browses the drive). */
#pragma once

#include <stddef.h>

#include "strbuf.h"

#define USBPIC_MAX_BYTES (32u * 1024 * 1024)
#define USBAUDIO_MAX_BYTES (100u * 1024 * 1024) /* songs for the home music */
#define USBFONT_MAX_BYTES (6u * 1024 * 1024)    /* fonts for the system font */
#define USBVIDEO_MAX_BYTES (300ull * 1024 * 1024) /* videos for the Animated Backgrounds */

/* local_dir: a folder on internal storage that is also searched, for
 * pictures copied over FTP (created if missing). */
void usbpics_init(const char *usb_fmt, const char *cache_dir, const char *local_dir);
/* JSON array: [{"path","name","folder","size"}...] of pictures found on USB
 * drives and in local_dir (top folder and up to four folders deep, so PS5
 * screenshot folders are included). */
int  usbpics_list_json(strbuf_t *sb);
/* 1 if path is a picture file on a USB drive or in local_dir (no "..",
 * known extension). */
int  usbpics_valid_path(const char *path);
/* Reads a USB picture into a malloc'd buffer. 0 on success. */
int  usbpics_read(const char *path, unsigned char **buf, size_t *len);
/* Square PNG preview (cached on internal storage). 0 on success. */
int  usbpics_thumb(const char *path, unsigned char **png, size_t *len);

/* The same for songs (.mp3, .wav) for the home music: list, check a path, read one (up to USBAUDIO_MAX_BYTES). */
int  usbpics_list_audio_json(strbuf_t *sb);
int  usbpics_valid_audio_path(const char *path);
int  usbpics_read_audio(const char *path, unsigned char **buf, size_t *len);

/* The same for fonts (.ttf, .otf) for the system font. */
int  usbpics_list_font_json(strbuf_t *sb);
int  usbpics_valid_font_path(const char *path);
int  usbpics_read_font(const char *path, unsigned char **buf, size_t *len);
/* The same for videos (.mp4, up to USBVIDEO_MAX_BYTES) for the Animated Backgrounds (copied, never read into memory). */
int  usbpics_list_video_json(strbuf_t *sb);
int  usbpics_valid_video_path(const char *path);
