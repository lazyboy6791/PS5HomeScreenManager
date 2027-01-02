/* Console-specific services. platform_ps5.c is used on the PS5,
 * platform_host.c for desktop testing. */
#pragma once

#include <stddef.h>
#include <stdint.h>

void plat_init(void);
/* Names the process (and the main thread) so a payload manager can list it as running. */
void plat_set_process_name(const char *name);
/* Fast install of a folder tile: where the staging folders go, and the clean-up of an earlier run's. */
void plat_set_stage_dir(const char *dir);
void plat_unmask_leftover(void);
void plat_stage_cleanup(void); /* the empty folders earlier installs left in the cover */
int  plat_is_mount(const char *path); /* 1 when the folder is a mount point (something is connected there) */
/* For the log: whose cover is on /user/app and how many entries the console sees there. */
void plat_app_dir_state(char *out, size_t n);
void plat_notify(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* Opens the PS5 web browser at url. Returns 0 on success. */
int  plat_launch_browser(const char *url);
/* The shell's helper library (going to the home screen, bringing a game to the front; idea by strongt1me): loaded once
 * at the start, never linked, so a firmware without it changes nothing. Writes one line for the log. 0 = ready. */
int  plat_shell_init(char *out, size_t n);
/* Goes to the home screen like the PS button does; the console closes its web browser on the way. Can take a moment,
 * so not on the menu server's thread. Returns the console's code (0 = accepted), -1 when the library isn't there. */
int  plat_go_home(void);
/* Brings the game that is already running to the front (the link its own tile has). Returns the same as plat_go_home. */
int  plat_show_game(const char *title_id);
/* 1 while the console's web browser is open */
int  plat_browser_open(void);
/* one line about the filesystem a path is on (type, device, read-only or writable) for the log; "" when unknown */
void plat_describe_mount(const char *path, char *out, size_t n);
/* the flags of the filesystem a path is on, as a short text (hex value and the main flags); "" when unknown */
void plat_mount_flags(const char *path, char *out, size_t n);
/* Read-only look at whether the filesystem a path is on could be made writable: who we run as, and whether its
 * device can be opened for writing (opened and closed at once, nothing written, no remount tried). One short text. */
void plat_remount_check(const char *path, char *out, size_t n);
/* Read-only: every process that has a file under prefix open or mapped, one line each ("pid name: path (open|mapped)").
 * Returns the number of lines, or -1 when the system can't be asked (out holds the reason). */
int  plat_files_in_use(const char *prefix, char *out, size_t n);
/* The console's language setting as the system reports it (a number). 0 on success, -1 if it can't be asked. */
int  plat_system_lang(int *out);
int  plat_registry_look(char *out, size_t n); /* read only: the account values of the user slots, for the log */
/* Loads the system libraries HSM loads itself (the registry library) at the very start, before any thread runs:
 * loading a library can hang on some firmware and then stops every thread (strongt1me's tip, 30 Dec 2026). */
void plat_preload_libs(void);
/* one user's account values (found by name): slot 1-16, account id (8 bytes as stored), type ("np" when activated), flags */
int  plat_account_get(const char *uname, int *slot, unsigned char id[8], char *type, size_t tn, int *flags);
int  plat_account_set(int slot, const unsigned char id[8], const char *type, int flags);
/* single registry values (for the fake sign-in); 0 ok */
int  plat_reg_get_str(int entity, char *buf, size_t n);
int  plat_reg_set_str(int entity, const char *val, size_t size);
int  plat_reg_get_int(int entity, int *val);
int  plat_reg_set_int(int entity, int val);
/* Writes the console's LAN IPv4 address. Returns 0 on success. */
int  plat_get_ip(char *buf, size_t n);
/* The console user's name for a user id (the number in a profile folder name, 0x1B82CFEC). 0 on success. */
int  plat_user_name(unsigned user_id, char *buf, size_t n);
int  plat_foreground_user_name(char *buf, size_t n); /* the name of the user who is signed in on the console */
int  plat_foreground_user_id(int *id); /* that user's id (the number in tbl_iconinfo_<id>). 0 on success */
/* Launcher (sceLncUtil) error codes Home Screen Manager handles itself. */
#define LNC_ERR_NOT_INITIALIZED   0x80940001
#define LNC_ERR_ALREADY_RUNNING   0x8094000c
#define LNC_ERR_KILL_NEEDED       0x80940010 /* another game must close first */
#define LNC_ERR_SUSPEND_NEEDED    0x80940011
#define LNC_ERR_APP_NOT_FOUND     0x80940031

/* Starts a game/app by title id for the signed-in user. Returns 0 on success
 * (*app_id = the running app's id), otherwise the system error code. */
int  plat_launch_app(const char *title_id, uint32_t *app_id);
/* App id of a running title. 0 if it is running. */
int  plat_app_id(const char *title_id, uint32_t *app_id);
/* The game (big app) running right now. 0 if there is one. */
int  plat_running_game(char *title_id, size_t n, uint32_t *app_id);
/* Read-only: the small app on top of the running game or home screen (the web browser is one), if the system says one is open.
 * 0 and its title id and app id, or -1 when none (or the system can't be asked). Only for a look, nothing is closed. */
int  plat_running_mini(char *title_id, size_t n, uint32_t *app_id);
/* Closes a running app. Writes what was tried into report. 0 on success. */
int  plat_kill_app(uint32_t app_id, char *report, size_t n);
/* GETs url (https on the console), following redirects. On HTTP 200, *out
 * holds a malloc'd body of *out_len bytes (at most max). Returns the HTTP
 * status, or a negative value on a network/TLS failure or oversize body.
 * *progress (optional) is updated with bytes received. */
/* What the last plat_http_get was doing when it failed ("" if nothing is known), for the log. */
const char *plat_http_last_step(void);
int  plat_http_get(const char *url, unsigned char **out, size_t *out_len,
                   size_t max, volatile long long *progress);
/* Registers the app folder app_dir/<title_id> (sce_sys/param.json +
 * icon0.png) as a home screen tile, or refreshes it. 0 on success. */
int  plat_app_install(const char *title_id, const char *app_dir);
/* The same for several tile folders at once (the console is shown only these, in one pass). */
int  plat_app_install_many(const char (*ids)[16], int n, const char *app_dir);
/* 1: the install leaves out HSM's cover over the apps folder (the console sees every app), for consoles that don't
 * register a folder tile the normal way */
void plat_install_set_nocover(int on);
/* Removes a tile installed with plat_app_install. 0 on success. */
int  plat_app_uninstall(const char *title_id);
/* Something that changes every time the console starts (the boot time).
 * 0 on success. */
int  plat_boot_id(char *out, size_t n);
/* Makes the filesystem a path is on writable (rw=1) or read-only again (rw=0), as a remount of the same device. 0 on success;
 * note gets what was tried (also on success), for the log. */
int  plat_remount(const char *path, int rw, char *note, size_t n);
/* Restarts the home screen process (SceShellUI). Returns 0 if it was signalled. */
int  plat_reload_shellui(void);
/* The process id of the home screen (SceShellUI): 0 if none runs right now, -1 if the process list can't be read. */
int  plat_shellui_pid(void);
/* The system software version like 13.60; 0 on success, -1 if it can't be read. */
int  plat_fw_version(char *out, size_t n);
/* 1 if OnionHEN is running (it creates /system_tmp/onionhen/ready). */
int  plat_onionhen(void);
