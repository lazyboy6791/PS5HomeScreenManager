/*
 * Home Screen Manager launcher: the native app that starts Home Screen Manager.
 * Built with ps5-native-app-boilerplate (GPL-3.0-or-later, BlackBearReloaded); this file is GPL-3.0 like the
 * rest of Home Screen Manager.
 *
 * Opening the app's tile:
 *   1. checks whether Home Screen Manager already answers on 127.0.0.1:9797;
 *   2. if not, sends the HomeScreenManager.elf that is bundled in this app (/app0/assets/) to the ELF loader
 *      (port 9021) and waits for it to come up;
 *   3. opens the Home Screen Manager menu in the browser.
 * It does not draw anything and never touches the home screen database. It ends through
 * sceSystemServiceLoadExec("exit"); returning from main would make the console report an app error.
 */

#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>

extern "C"
{
    struct notify_request_t
    {
        char useless1[45];
        char message[3075];
    };
    int sceKernelSendNotificationRequest(int device, notify_request_t *req, size_t size, int blocking);
    int sceUserServiceInitialize(void *);
    int sceSystemServiceLaunchWebBrowser(const char *uri, void *);
    int sceSystemServiceHideSplashScreen();
    int sceSystemServiceLoadExec(const char *path, const char **arguments);
}

namespace
{
#ifndef SO_NOSIGPIPE
#define SO_NOSIGPIPE 0x0800 // FreeBSD (the PS5): a write to a closed connection fails with EPIPE instead of killing the app
#endif

constexpr int menu_port = 9797;
constexpr int loader_port = 9021;
constexpr const char *menu_url = "http://127.0.0.1:9797/";
constexpr const char *payload_path = "/app0/assets/HomeScreenManager.elf";
// The copy that an update from GitHub (or a file from USB) leaves in Home Screen Manager's own data folder.
constexpr const char *updated_path = "/data/homescreenmanager/HomeScreenManager.elf";

// One line per step in /data/homescreenmanager/hsm_launcher.txt (the file is started afresh by every launch). When the console
// reports an app error, the last line shows how far the launcher got. Never fails the launcher: no file, no trace.
constexpr const char *trace_path = "/data/homescreenmanager/hsm_launcher.txt";
void trace(const char *fmt, ...)
{
    static bool first = true;
    std::FILE *f = std::fopen(trace_path, first ? "w" : "a");
    first = false;
    if (!f)
        return;
    char line[300];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    std::fprintf(f, "%s\n", line);
    std::fflush(f);
    std::fclose(f);
}

void notify(const char *fmt, ...)
{
    notify_request_t req;
    std::memset(&req, 0, sizeof(req));
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(req.message, sizeof(req.message), fmt, ap);
    va_end(ap);
    trace("notify: %s", req.message);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    trace("notify: done");
    std::printf("[HSM launcher] %s\n", req.message);
}

// Every socket of this app has time limits: when Home Screen Manager (or the loader) is frozen, a plain
// connect/read would wait forever and the app, which has no window, would sit there with an empty screen.
int connect_local(int port)
{
    const int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0)
        return -1;
    // A write to a connection the other side has closed must not end this app (SIGPIPE would).
    const int nosigpipe = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &nosigpipe, sizeof(nosigpipe));
    timeval tv{};
    tv.tv_sec = 3;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(static_cast<uint16_t>(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);
    int rc = connect(s, reinterpret_cast<sockaddr *>(&a), sizeof(a));
    if (rc != 0)
    {
        pollfd p{};
        p.fd = s;
        p.events = POLLOUT;
        int err = 0;
        socklen_t el = sizeof(err);
        if (poll(&p, 1, 2000) != 1 || getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) != 0 || err != 0)
        {
            close(s);
            return -1;
        }
    }
    fcntl(s, F_SETFL, flags);
    return s;
}

// True only when Home Screen Manager really answers a request. A port that merely accepts the connection is not
// enough: after rest mode, or after the payload was stopped, the old socket can still accept connections while
// nothing behind it answers, and trusting it kept the tile from ever starting Home Screen Manager again.
bool hsm_answers()
{
    const int s = connect_local(menu_port);
    if (s < 0)
        return false;
    const char request[] = "GET /api/ping HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
    bool ok = false;
    if (write(s, request, sizeof(request) - 1) > 0)
    {
        char reply[16] = {};
        const ssize_t n = read(s, reply, sizeof(reply) - 1); // gives up after 3 seconds
        ok = n >= 5 && std::strncmp(reply, "HTTP/", 5) == 0;
    }
    close(s);
    return ok;
}

bool hsm_running()
{
    const int s = connect_local(menu_port);
    if (s < 0)
        return false;
    close(s);
    return true;
}

// The ELF loader takes the raw bytes of the file and reads until we close the connection.
// 0 = sent, -1 = the file is missing, -2 = no loader answers, -3 = writing failed.
int send_payload(const char *path)
{
    std::FILE *f = std::fopen(path, "rb");
    if (!f)
        return -1;
    const int s = connect_local(loader_port);
    if (s < 0)
    {
        std::fclose(f);
        return -2;
    }
    static char buf[65536];
    int rc = 0;
    std::size_t n;
    while (rc == 0 && (n = std::fread(buf, 1, sizeof(buf), f)) > 0)
    {
        std::size_t off = 0;
        while (off < n)
        {
            const ssize_t w = write(s, buf + off, n - off);
            if (w <= 0)
            {
                trace("send to loader: write stopped after %lld bytes", static_cast<long long>(off));
                rc = -3;
                break;
            }
            off += static_cast<std::size_t>(w);
        }
    }
    std::fclose(f);
    close(s);
    return rc;
}

// The version inside a payload file, as 0 when there is none: the file carries "HOMESCREENMANAGER-ELF-VERSION=x.y.z;".
// Returns false if the file is missing, is not an ELF, or has no marker.
bool payload_version(const char *path, int v[3])
{
    std::FILE *f = std::fopen(path, "rb");
    if (!f)
        return false;
    // plain malloc: this app has no C++ exception support to link against
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (size < 1024 || size > 64L * 1024 * 1024)
    {
        std::fclose(f);
        return false;
    }
    char *base = static_cast<char *>(std::malloc(static_cast<std::size_t>(size)));
    if (!base)
    {
        std::fclose(f);
        return false;
    }
    const std::size_t got = std::fread(base, 1, static_cast<std::size_t>(size), f);
    std::fclose(f);
    struct Buf
    {
        char *p;
        std::size_t n;
        ~Buf() { std::free(p); }
        const char *data() const { return p; }
        char operator[](std::size_t i) const { return p[i]; }
        std::size_t size() const { return n; }
    } data{base, got};
    if (data.size() < 1024 || std::memcmp(data.data(), "\x7f" "ELF", 4) != 0)
        return false;
    static const char key[] = "HOMESCREENMANAGER-ELF-VERSION=";
    const std::size_t kl = sizeof(key) - 1;
    // the text also appears without a version (the code that reads it): go on until one has "x.y.z;"
    for (std::size_t i = 0; i + kl + 2 < data.size(); ++i)
    {
        if (std::memcmp(data.data() + i, key, kl) != 0)
            continue;
        int part = 0, val = 0;
        bool digits = false, ok = false;
        int w[3] = {0, 0, 0};
        for (std::size_t j = i + kl; j < data.size() && part < 3; ++j)
        {
            const char c = data[j];
            if (c >= '0' && c <= '9')
            {
                val = val * 10 + (c - '0');
                digits = true;
            }
            else if ((c == '.' || c == ';') && digits)
            {
                w[part++] = val;
                val = 0;
                digits = false;
                if (c == ';')
                {
                    ok = true;
                    break;
                }
            }
            else
                break;
        }
        if (ok)
        {
            v[0] = w[0];
            v[1] = w[1];
            v[2] = w[2];
            return true;
        }
    }
    return false;
}

// The payload to start: the updated copy in the data folder when it is newer than the one bundled in this app,
// otherwise the bundled one (a new app version with a newer payload wins over an old updated copy).
const char *choose_payload()
{
    int a[3], b[3];
    if (!payload_version(updated_path, a))
        return payload_path;
    if (!payload_version(payload_path, b))
        return updated_path;
    for (int i = 0; i < 3; ++i)
        if (a[i] != b[i])
            return a[i] > b[i] ? updated_path : payload_path;
    return payload_path;
}

// Asks the running Home Screen Manager to open its menu once this app has closed (a browser started by an
// app that then exits is closed with it). Older versions do not know the request: false means ask the browser
// ourselves.
// 1 = asked, 0 = HSM answered but doesn't know the request (an older version), -1 = it is running but does not
// answer (frozen).
int ask_hsm_to_open_menu()
{
    const int s = connect_local(menu_port);
    trace("menu request: connect %s", s < 0 ? "failed" : "ok");
    if (s < 0)
        return -1;
    const char request[] = "POST /api/open_menu?delay=1500 HTTP/1.0\r\nHost: 127.0.0.1\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    const ssize_t w = write(s, request, sizeof(request) - 1);
    trace("menu request: wrote %d bytes", static_cast<int>(w));
    if (w <= 0)
    {
        close(s);
        return -1;
    }
    char reply[64] = {};
    const ssize_t n = read(s, reply, sizeof(reply) - 1); // gives up after 3 seconds
    trace("menu request: read %d bytes", static_cast<int>(n));
    close(s);
    if (n <= 0)
        return -1;
    return n >= 12 && std::strncmp(reply + 9, "200", 3) == 0 ? 1 : 0;
}

// A native app must not return from main or call exit(): the console then reports "something is wrong with
// the game or app". The way to end is sceSystemServiceLoadExec("exit"), as the kit's own examples do.
[[noreturn]] void finish(unsigned int wait_us = 3000000)
{
    usleep(wait_us); // let the notification come up first
    trace("calling LoadExec exit");
    sceSystemServiceLoadExec("exit", nullptr);
    for (;;)
        usleep(1000000); // never return from main
}
} // namespace

int main()
{
    trace("launcher started");
    sceSystemServiceHideSplashScreen();
    trace("splash hidden");
    sceUserServiceInitialize(nullptr);
    trace("user service initialised");
    const bool port_open = hsm_running();
    const bool running = port_open && hsm_answers();
    trace("port %d accepts connections: %s, HSM answers a request: %s", menu_port, port_open ? "yes" : "no", running ? "yes" : "no");
    if (!running)
    {
        const char *payload = choose_payload();
        trace("payload chosen: %s", payload);
        const int rc = send_payload(payload);
        trace("send to loader (port %d): rc=%d (0 = sent, -1 file missing, -2 no loader, -3 write failed)", loader_port, rc);
        if (rc == -1)
        {
            notify("Home Screen Manager: %s is missing.", payload);
            finish();
        }
        if (rc == -2)
        {
            notify("Home Screen Manager: no ELF loader answers on port %d. Start your jailbreak's loader first.",
                   loader_port);
            finish();
        }
        if (rc != 0)
        {
            notify("Home Screen Manager: sending the payload failed.");
            finish();
        }
        int polls = 0;
        for (; polls < 40 && !hsm_answers(); ++polls)
            usleep(250000); // up to 10 seconds
        const bool up = hsm_answers();
        trace("waited %d polls (250 ms each): HSM %s", polls, up ? "is up" : "did not come up");
        if (!up)
        {
            notify("Home Screen Manager did not start. Try again, or load it from your payload manager.");
            finish();
        }
        notify("Home Screen Manager started.");
    }
    const int asked = ask_hsm_to_open_menu();
    trace("asked HSM to open the menu: %d (1 = asked, 0 = HSM too old, -1 = no answer)", asked);
    if (asked == 1)
    {
        trace("finishing (HSM opens the menu itself)");
        finish(500000); // HSM opens the menu 1.5 seconds from now, after this app has closed
    }
    if (asked < 0)
    {
        notify("Home Screen Manager is running but does not answer. Close it in your payload manager, or restart the console.");
        finish();
    }
    trace("opening the menu in the browser ourselves");
    sceSystemServiceLaunchWebBrowser(menu_url, nullptr);
    finish();
}
