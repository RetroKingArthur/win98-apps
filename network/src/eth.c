/* eth.c - watches the wired port, whichever card it is.
 *
 * Windows 98 neither notices a cable nor asks for an address when one is
 * plugged in. Every 2 s the card's driver is asked whether the cable is in
 * (tr_link, through W98NET.VXD). A change counts after two readings in a
 * row (so 2-4 s). The address is looked up every 5 s until there is one,
 * then every 30 s: GetAdaptersInfo is slow on Windows 98. Cable in: Wi-Fi
 * off (wifi_set_wired) and a DHCP renew on the wired adapter. Cable out:
 * the wired address is released (so its gateway goes away) and Wi-Fi comes
 * back. */
#include "eth.h"
#include "wifi.h"
#include "transport.h"
#include "iphlp.h"
#include "log.h"

static HWND notify_wnd;
static CRITICAL_SECTION lock;
static eth_status status;

/* the wired adapter: set once, before the first reading */
static char desc[128];
static unsigned char mac[6];

static void publish(int state, int speed, const char *ip)
{
    int changed;
    EnterCriticalSection(&lock);
    changed = status.state != state || lstrcmpA(status.ip, ip) || status.speed != speed;
    status.state = state;
    status.speed = speed;
    lstrcpynA(status.ip, ip, sizeof(status.ip));
    LeaveCriticalSection(&lock);
    if (changed)
        PostMessageA(notify_wnd, WM_WIFI_STATUS, 0, 0);
}

static int usable(const char *ip)
{
    /* nothing, or Windows' own fallback (169.254.x.x) after a DHCP timeout */
    return ip[0] && !(ip[0] == '1' && ip[1] == '6' && ip[2] == '9' && ip[3] == '.' &&
                      ip[4] == '2' && ip[5] == '5' && ip[6] == '4' && ip[7] == '.');
}

/* the wired adapter in Windows' list: by its address, else by its name */
static long find(char *ip)
{
    static const unsigned char by_name[6];
    long idx = iph_find(mac, desc, ip);
    return idx >= 0 ? idx : iph_find(by_name, desc, ip);
}

static void cable_in(int speed, int at_start)
{
    char ip[16];
    long idx;
    wt_log("cable: connected (%d Mbit/s)%s", speed, at_start ? " at start" : "");
    wifi_set_wired(1);
    idx = find(ip);
    publish(ETH_UP, speed, usable(ip) ? ip : "");
    if (idx < 0) {
        wt_log("cable: the wired adapter is not in Windows' list");
        return;
    }
    /* at start Windows has asked for an address already; after a plug-in
       (released when unplugged) or without a usable one: ask now */
    if (!at_start || !usable(ip)) {
        if (iph_dhcp(idx, 0, 1) != 0)
            iph_dhcp(idx, 1, 1);
        find(ip);
        wt_log("cable: address %s", ip[0] ? ip : "(none)");
        publish(ETH_UP, speed, usable(ip) ? ip : "");
    }
}

static void cable_out(int at_start)
{
    char ip[16];
    long idx;
    wt_log("cable: not connected%s", at_start ? " at start" : "");
    idx = find(ip);
    if (idx >= 0 && ip[0])
        iph_dhcp(idx, 1, 0);        /* drop the wired gateway: Wi-Fi's is the one */
    publish(ETH_DOWN, 0, "");
    wifi_set_wired(0);
}

static DWORD WINAPI eth_thread(LPVOID p)
{
    tr_handle *h;
    char wifi_key[32];
    int shown = -1, pending = -1, link, speed;
    DWORD last_ip = 0;
    (void)p;
    for (;;) {                      /* the Wi-Fi worker loads W98NET.VXD and picks its adapter */
        int t = wifi_transport_state();
        if (t > 0)
            break;
        if (t < 0)
            return 0;
        Sleep(100);
    }
    wifi_get_adapter(wifi_key, sizeof(wifi_key), 0);
    h = tr_find_wired(wifi_key, desc, sizeof(desc), mac);
    if (!h) {
        wt_log("cable: no wired adapter whose driver says whether the cable is in");
        return 0;
    }
    for (;;) {
        if (tr_link(h, &link, &speed) == 0) {
            if (link == shown) {
                pending = -1;
                if (shown == 1 && GetTickCount() - last_ip >= (status.ip[0] ? 30000u : 5000u)) {
                    char ip[16];
                    last_ip = GetTickCount();
                    find(ip);
                    publish(ETH_UP, speed, usable(ip) ? ip : "");
                }
            } else if (shown < 0 || link == pending) {
                int at_start = shown < 0;
                shown = link;
                pending = -1;
                if (shown)
                    cable_in(speed, at_start);
                else
                    cable_out(at_start);
                last_ip = GetTickCount();
            } else
                pending = link;     /* wait for a second reading */
        }
        Sleep(2000);
    }
    return 0;
}

void eth_start(HWND notify)
{
    DWORD id;
    HANDLE h;
    notify_wnd = notify;
    InitializeCriticalSection(&lock);
    status.state = ETH_NONE;
    h = CreateThread(0, 0, eth_thread, 0, 0, &id);
    if (h)
        CloseHandle(h);
}

void eth_get_status(eth_status *st)
{
    EnterCriticalSection(&lock);
    *st = status;
    LeaveCriticalSection(&lock);
}
