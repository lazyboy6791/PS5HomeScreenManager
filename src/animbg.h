/* Animated Backgrounds: LiveShell 1.7.0 by ZiZc3 (GPL-3.0), built from third_party/animated_backgrounds and carried
 * inside Home Screen Manager. Home Screen Manager hands it to the ELF loader (port 9021), as if it had been loaded from a
 * payload manager. It then runs on its own and answers on 127.0.0.1:9050 (only on the console itself); Home Screen
 * Manager's menu sets it up through that. Everything is kept in <data dir>/animated_backgrounds. */
#pragma once

#include <stddef.h>

#include "http.h"
#include "strbuf.h"

void animbg_init(const char *data_dir);
/* At Home Screen Manager's start: starts the animated background after the chosen delay (if it is switched on), and
 * watches for a crash stop or a failed start to show a notification. */
void animbg_start(void);
/* Just before Home Screen Manager restarts the home screen (before = 1), and again if that failed (before = 0). */
void animbg_planned_restart(int before);

/* The menu. Each answers the request itself (JSON). */
void animbg_get(int fd);                         /* GET  /api/anim */
void animbg_upload(int fd, http_req_t *r);       /* POST /api/anim/upload?name= (the video is the body) */
void animbg_usb(int fd, http_req_t *r);          /* POST /api/anim/usb?path= */
void animbg_usb_list(int fd);                    /* GET  /api/anim/usb_list */
void animbg_remove(int fd, http_req_t *r);       /* POST /api/anim/remove?name= */
void animbg_apply(int fd, http_req_t *r);        /* POST /api/anim/apply?... */
void animbg_look(int fd, http_req_t *r);         /* POST /api/anim/look?volume=&dim=&vignette= (while the video plays) */
void animbg_off(int fd, http_req_t *r);          /* POST /api/anim/off: the video off, the settings stay */
void animbg_pic_add(int fd, http_req_t *r);      /* POST /api/anim/pic_add (the picture is the body, or ?usb=) */
void animbg_pic_remove(int fd, http_req_t *r);   /* POST /api/anim/pic_remove?name= */
void animbg_pic_original(int fd, http_req_t *r); /* POST /api/anim/pic_original: all uploaded wallpapers go */
void animbg_pic_thumb(int fd, const char *query); /* GET /api/anim/pic_thumb?name= */
void animbg_set_appmeta(const char *appmeta_dir); /* where the uploaded wallpapers go (<appmeta>/hsm_animbg) */
void animbg_pic_moment(void); /* a game started/closed or a folder opened: the effect and wallpaper timers may bring new ones */

/* For tests and diagnostics: the video check. 0 = the console can play it here, else why not (in why). */
int animbg_check_video(const char *path, char *why, size_t n);
