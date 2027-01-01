/* vxdio.c - transport for wifi.c using our own W98NET.VXD.
 * Implements transport.h. The VxD is loaded
 * dynamically from the program directory: CreateFile("\\.\<dir>\W98NET.VXD"). */
#include "transport.h"
#include "ndis80211.h"
#include "log.h"
#include "wifi.h"
#include "w98net_api.h"     /* drivers/ (build.sh adds the -I) */

const char *transport_missing_text = "W98NET.VXD could not be loaded";

static HANDLE vxd = INVALID_HANDLE_VALUE;

struct tr_handle {
    DWORD adapter;                  /* W98NET.VXD's number for it */
    char key[16];                   /* Class\Net key name; "" = not in use */
    unsigned char *in, *out;        /* IN_SIZE, OUT_SIZE */
};
#define IN_SIZE     (sizeof(W98NET_OID_IN) + W98NET_OID_MAX)
#define OUT_SIZE    (sizeof(W98NET_OID_OUT) + W98NET_OID_MAX)
static struct tr_handle handles[W98NET_ADAPTERS];

static int vioctl(DWORD code, const void *in, DWORD in_len, void *out, DWORD out_len, DWORD *ret)
{
    DWORD r = 0;
    BOOL ok = DeviceIoControl(vxd, code, (void *)in, in_len, out, out_len, &r, 0);
    if (ret)
        *ret = r;
    return ok ? 0 : -1;
}

static int get_info(W98NET_INFO *inf)
{
    DWORD r;
    ZeroMemory(inf, sizeof(*inf));
    return vioctl(W98NET_IOCTL_INFO, 0, 0, inf, sizeof(*inf), &r) == 0 && r == sizeof(*inf) ? 0 : -1;
}

static int get_adapter(DWORD adapter, W98NET_ADAPTER *a)
{
    DWORD r;
    ZeroMemory(a, sizeof(*a));
    return vioctl(W98NET_IOCTL_ADAPTER, &adapter, sizeof(adapter), a, sizeof(*a), &r) == 0 && r == sizeof(*a) ? 0 : -1;
}

int tr_load(void)
{
    char path[MAX_PATH + 8], dev[MAX_PATH + 16];
    int i;
    W98NET_INFO inf;
    if (vxd != INVALID_HANDLE_VALUE)
        return 0;
    /* installed location: the Windows SYSTEM folder; otherwise next to the exe */
    i = (int)GetSystemDirectoryA(path, MAX_PATH);
    if (i > 0 && i < MAX_PATH - 13) {
        lstrcpyA(path + i, path[i - 1] == '\\' ? "W98NET.VXD" : "\\W98NET.VXD");
        if (GetFileAttributesA(path) == 0xFFFFFFFF)
            i = 0;
    } else
        i = 0;
    if (!i) {
        GetModuleFileNameA(0, path, MAX_PATH);
        for (i = lstrlenA(path); i > 0 && path[i - 1] != '\\'; i--)
            ;
        lstrcpyA(path + i, "W98NET.VXD");
    }
    wsprintfA(dev, "\\\\.\\%s", path);
    wt_log("loading VxD: CreateFile(%s)...", dev);
    vxd = CreateFileA(dev, 0, 0, 0, OPEN_EXISTING, 0, 0);
    wt_log("CreateFile returned %s", vxd == INVALID_HANDLE_VALUE ? "an error" : "a handle");
    if (vxd == INVALID_HANDLE_VALUE) {
        wt_log("CreateFile(%s) failed, error %lu; trying \\\\.\\W98NET.VXD", dev, GetLastError());
        vxd = CreateFileA("\\\\.\\W98NET.VXD", 0, 0, 0, OPEN_EXISTING, 0, 0);
    }
    if (vxd == INVALID_HANDLE_VALUE) {
        wt_log("W98NET.VXD could not be loaded, error %lu", GetLastError());
        return -1;
    }
    if (get_info(&inf) != 0) {
        wt_log("W98NET.VXD: INFO request failed");
        return -1;
    }
    wt_log("W98NET.VXD loaded: version %lu, protocol status %08lx", inf.version, inf.protocol_status);
    if (inf.version < W98NET_VERSION) {
        /* a dynamic VxD stays loaded until Windows restarts */
        wt_log("W98NET.VXD in memory is version %lu, this program needs %d - restart Windows",
               inf.version, W98NET_VERSION);
        transport_missing_text = "Restart Windows to load the updated W98NET.VXD";
        return -1;
    }
    if (inf.protocol_status != 0) {
        wt_log("W98NET.VXD: NdisRegisterProtocol failed");
        return -1;
    }
    return 0;
}

/* opens an adapter by its Class\Net key name and waits for it */
tr_handle *tr_open(const char *name)
{
    W98NET_OPENED o;
    W98NET_ADAPTER a;
    DWORD ret, start = GetTickCount();
    tr_handle *h = 0;
    int i;
    if (!name[0] || lstrlenA(name) >= (int)sizeof(h->key))
        return 0;
    for (i = 0; i < W98NET_ADAPTERS; i++)
        if (!lstrcmpA(handles[i].key, name))
            return &handles[i];
    for (i = 0; i < W98NET_ADAPTERS && !h; i++)
        if (!handles[i].key[0])
            h = &handles[i];
    if (!h)
        return 0;
    if (!h->in)
        h->in = (unsigned char *)GlobalAlloc(GMEM_FIXED, IN_SIZE);
    if (!h->out)
        h->out = (unsigned char *)GlobalAlloc(GMEM_FIXED, OUT_SIZE);
    if (!h->in || !h->out)
        return 0;
    if (vioctl(W98NET_IOCTL_OPEN, name, (DWORD)lstrlenA(name) + 1, &o, sizeof(o), &ret) != 0 || ret != sizeof(o))
        return 0;
    if (o.status != 0 && o.status != 0x103) {
        wt_log("  open %s: NDIS status %08lx", name, o.status);
        return 0;
    }
    while (get_adapter(o.adapter, &a) == 0 && a.state == W98NET_OPENING) {
        if (GetTickCount() - start > 5000)
            break;
        Sleep(20);
    }
    wt_log("  open %s -> adapter %lu, state %lu, status %08lx", name, o.adapter, a.state, a.open_status);
    if (a.state != W98NET_OPEN)
        return 0;
    h->adapter = o.adapter;
    lstrcpyA(h->key, name);
    return h;
}

void tr_close(tr_handle *h)
{
    if (!h || !h->key[0])
        return;
    vioctl(W98NET_IOCTL_CLOSE, &h->adapter, sizeof(h->adapter), 0, 0, 0);
    h->key[0] = 0;
    Sleep(200);
}

static void log_counters(tr_handle *h, const char *why)
{
    W98NET_ADAPTER a;
    if (get_adapter(h->adapter, &a) == 0)
        wt_log("VxD %s, adapter %s: requests %lu, pended %lu, completed %lu, abandoned %lu, busy %lu; "
               "rx eapol %lu dropped %lu truncated %lu; tx %lu failed %lu; last indication %08lx",
               why, h->key, a.req_total, a.req_pended, a.req_completed, a.req_abandoned, a.req_busy,
               a.rx_eapol, a.rx_dropped, a.rx_truncated, a.tx_frames, a.tx_failed,
               a.last_indication);
}

/* Run one OID request through the VxD. Requests NDIS completes later are
 * polled for up to 2 s, then abandoned (the VxD keeps the slot until NDIS
 * completes it, so a stuck request never blocks the others). */
static int oid_request(tr_handle *h, int set, DWORD oid, void *buf, DWORD *len)
{
    W98NET_OID_IN q;
    W98NET_OID_OUT *r = (W98NET_OID_OUT *)h->out;
    DWORD ret = 0, start = GetTickCount();
    W98NET_SLOT slot;
    if (*len > W98NET_OID_MAX)
        *len = W98NET_OID_MAX;
    q.adapter = h->adapter;
    q.set = set ? 1 : 0;
    q.oid = oid;
    q.length = *len;
    CopyMemory(h->in, &q, sizeof(q));
    if (set)
        CopyMemory(h->in + sizeof(q), buf, *len);
    if (vioctl(W98NET_IOCTL_OID, h->in, sizeof(q) + (set ? *len : 0), h->out, OUT_SIZE, &ret) != 0
        || ret < sizeof(*r)) {
        log_counters(h, "rejected request");
        return -1;
    }
    slot.adapter = h->adapter;
    slot.slot = r->slot;
    while (r->state == W98NET_REQ_PENDING) {
        if (GetTickCount() - start > 2000) {
            wt_log("OID %08lx: no completion after 2 s, abandoned (slot %lu)", oid, slot.slot);
            vioctl(W98NET_IOCTL_OID_ABANDON, &slot, sizeof(slot), 0, 0, &ret);
            log_counters(h, "after abandon");
            return -1;
        }
        Sleep(5);
        if (vioctl(W98NET_IOCTL_OID_RESULT, &slot, sizeof(slot), h->out, OUT_SIZE, &ret) != 0
            || ret < sizeof(*r))
            return -1;
    }
    if (r->state != W98NET_REQ_DONE || r->status != 0)
        return -1;
    if (!set) {
        DWORD n = ret > sizeof(*r) ? ret - sizeof(*r) : 0;
        if (n > *len) n = *len;
        CopyMemory(buf, h->out + sizeof(*r), n);
        *len = n;
    }
    return 0;
}

int tr_oid_get(tr_handle *h, DWORD oid, void *buf, DWORD *len)
{
    static int logged;
    int r = oid_request(h, 0, oid, buf, len);
    if (r && logged < 50) {
        logged++;
        wt_log("OID query %08lx failed (status %08lx)", oid, ((W98NET_OID_OUT *)h->out)->status);
    }
    return r;
}

int tr_oid_set(tr_handle *h, DWORD oid, const void *buf, DWORD len)
{
    int r = oid_request(h, 1, oid, (void *)buf, &len);
    if (r || wifi_debug)
        wt_log("OID set %08lx (%lu bytes) -> %s %08lx", oid, len, r ? "FAILED" : "ok",
           ((W98NET_OID_OUT *)h->out)->status);
    return r;
}

int tr_send(tr_handle *h, const void *frame, DWORD len)
{
    unsigned char b[4 + 1600];
    DWORD st = 0xFFFFFFFF, ret;
    if (len > sizeof(b) - 4)
        return -1;
    CopyMemory(b, &h->adapter, 4);
    CopyMemory(b + 4, frame, len);
    if (vioctl(W98NET_IOCTL_SEND, b, 4 + len, &st, sizeof(st), &ret) != 0)
        return -1;
    if (st != 0)
        wt_log("send: NDIS status %08lx", st);
    return st == 0 ? 0 : -1;
}

int tr_capture_eapol(tr_handle *h)
{
    /* NDIS only indicates frames to a binding whose packet filter is set:
     * directed frames are enough for the EAPOL handshake (the VxD keeps only
     * ethertype 0x888E). */
    DWORD filter = 0x00000001 /* NDIS_PACKET_TYPE_DIRECTED */, len = 4;
    if (oid_request(h, 1, 0x0001010E /* OID_GEN_CURRENT_PACKET_FILTER */, &filter, &len) != 0) {
        wt_log("could not set the receive filter - EAPOL frames will not arrive");
        return -1;
    }
    wt_log("receive filter set (directed frames)");
    return 0;
}

int tr_receive(tr_handle *h, tr_frame_cb cb, void *ctx)
{
    static unsigned char frame[1600];
    DWORD n = 0;
    if (vioctl(W98NET_IOCTL_RECV, &h->adapter, sizeof(h->adapter), frame, sizeof(frame), &n) != 0)
        return -1;
    if (n == 0)
        return 1;                   /* nothing waiting: the caller picks the pause */
    cb(frame, n, ctx);
    return 0;
}

static int has_word(const char *d, const char *const *words)
{
    int i, j;
    for (i = 0; words[i]; i++) {
        int wl = lstrlenA(words[i]);
        for (j = 0; d[j]; j++) {
            int k = 0;
            while (k < wl && d[j + k] && ((d[j + k] | 32) == (words[i][k] | 32))) k++;
            if (k == wl) return 1;
        }
    }
    return 0;
}

/* Only says which adapters to try first. "Atheros" alone also names wired
 * ports ("Atheros AR8132 Fast Ethernet"). */
static int is_wireless_desc(const char *d)
{
    static const char *const yes[] = { "Atheros", "Wireless", "WiFi", "Wi-Fi", "WLAN", "802.11", 0 };
    static const char *const no[] = { "Ethernet", 0 };
    return has_word(d, yes) && !has_word(d, no);
}

#define REG_NET "System\\CurrentControlSet\\Services\\Class\\Net"

void tr_adapter_desc(const char *key, char *desc, int len)
{
    HKEY net, k;
    DWORD sz = (DWORD)len, type;
    desc[0] = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, REG_NET, 0, KEY_READ, &net) != ERROR_SUCCESS)
        return;
    if (RegOpenKeyExA(net, key, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "DriverDesc", 0, &type, (LPBYTE)desc, &sz) != ERROR_SUCCESS || type != REG_SZ)
            desc[0] = 0;
        desc[len - 1] = 0;
        RegCloseKey(k);
    }
    RegCloseKey(net);
}

int tr_list_adapters(tr_adapter *out, int max)
{
    HKEY net;
    DWORD idx;
    int n = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, REG_NET, 0, KEY_READ, &net) != ERROR_SUCCESS)
        return 0;
    for (idx = 0; n < max && RegEnumKeyA(net, idx, out[n].key, sizeof(out[n].key)) == ERROR_SUCCESS; idx++) {
        tr_adapter_desc(out[n].key, out[n].desc, sizeof(out[n].desc));
        if (!out[n].desc[0])
            continue;
        out[n].looks_wireless = is_wireless_desc(out[n].desc);
        n++;
    }
    RegCloseKey(net);
    return n;
}

static int is_wireless(tr_handle *h)
{
    unsigned char ssid[36];
    DWORD len = sizeof(ssid);
    return oid_request(h, 0, OID_802_11_SSID, ssid, &len) == 0;
}

/* open one adapter and check that it is a wireless one */
static int try_adapter(const char *key, char *name, int name_len, unsigned char mac[6])
{
    char desc[128];
    tr_handle *h;
    tr_adapter_desc(key, desc, sizeof(desc));
    wt_log("adapter %s: %s", key, desc);
    h = tr_open(key);
    if (h) {
        DWORD ml = 6;
        if (is_wireless(h) && oid_request(h, 0, OID_802_3_CURRENT_ADDRESS, mac, &ml) == 0) {
            DWORD la = 1514, la_len = 4;
            lstrcpynA(name, key, name_len);
            wt_log("  -> wireless, MAC %02x:%02x:%02x:%02x:%02x:%02x",
                   mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
            /* make sure whole EAPOL frames fit in the receive lookahead */
            oid_request(h, 1, 0x0001010F /* OID_GEN_CURRENT_LOOKAHEAD */, &la, &la_len);
            return 0;
        }
        wt_log("  -> not a wireless adapter");
        tr_close(h);
    }
    return -1;
}

int tr_find_wireless(const char *preferred, char *name, int name_len, unsigned char mac[6])
{
    tr_adapter a[32];
    int n, i, pass;
    if (preferred && preferred[0]) {
        wt_log("trying the chosen adapter %s first", preferred);
        if (try_adapter(preferred, name, name_len, mac) == 0)
            return 0;
        wt_log("the chosen adapter %s did not work - detecting automatically", preferred);
    }
    n = tr_list_adapters(a, 32);
    if (n == 0)
        wt_log("no network adapters listed under Class\\Net");
    /* pass 0: adapters that look wireless, pass 1: everything else */
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < n; i++) {
            if (a[i].looks_wireless != (pass == 0))
                continue;
            if (preferred && !lstrcmpA(a[i].key, preferred))
                continue;           /* already tried */
            if (try_adapter(a[i].key, name, name_len, mac) == 0)
                return 0;
        }
    return -1;
}

/* ------------------------------------------------------------ the cable */

/* is the adapter a card, on a bus? Its device then has an entry under
 * Enum\<bus>\<id>\<instance> that names the Class\Net key as its driver.
 * Dial-Up, VPN and the like are under Enum\Root. */
static int on_a_bus(const char *key)
{
    static const char *const buses[] = { "PCI", "PCMCIA", "USB", "ISAPNP", 0 };
    char path[32], want[24], id[200], inst[200], v[64];
    HKEY bus, dev, k;
    DWORD i, j, sz, type;
    int b, found = 0;
    wsprintfA(want, "Net\\%s", key);
    for (b = 0; buses[b] && !found; b++) {
        wsprintfA(path, "Enum\\%s", buses[b]);
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &bus) != ERROR_SUCCESS)
            continue;
        for (i = 0; !found && RegEnumKeyA(bus, i, id, sizeof(id)) == ERROR_SUCCESS; i++) {
            if (RegOpenKeyExA(bus, id, 0, KEY_READ, &dev) != ERROR_SUCCESS)
                continue;
            for (j = 0; !found && RegEnumKeyA(dev, j, inst, sizeof(inst)) == ERROR_SUCCESS; j++) {
                if (RegOpenKeyExA(dev, inst, 0, KEY_READ, &k) != ERROR_SUCCESS)
                    continue;
                sz = sizeof(v);
                if (RegQueryValueExA(k, "Driver", 0, &type, (LPBYTE)v, &sz) == ERROR_SUCCESS && type == REG_SZ) {
                    v[sizeof(v) - 1] = 0;
                    found = !lstrcmpiA(v, want);
                }
                RegCloseKey(k);
            }
            RegCloseKey(dev);
        }
        RegCloseKey(bus);
    }
    return found;
}

int tr_link(tr_handle *h, int *link, int *speed)
{
    DWORD v = 0, len = 4;
    *speed = 0;
    if (oid_request(h, 0, OID_GEN_MEDIA_CONNECT_STATUS, &v, &len) != 0 || len != 4)
        return -1;
    *link = v == 0;                 /* NdisMediaStateConnected */
    v = 0;
    len = 4;
    if (*link && oid_request(h, 0, 0x00010107 /* OID_GEN_LINK_SPEED */, &v, &len) == 0 && len == 4)
        *speed = (int)(v / 10000);  /* in units of 100 bit/s */
    return 0;
}

tr_handle *tr_find_wired(const char *wifi_key, char *desc, int desc_len, unsigned char mac[6])
{
    static tr_adapter a[32];
    tr_handle *h;
    int n = tr_list_adapters(a, 32), i, link, speed;
    for (i = 0; i < n; i++) {
        DWORD ml = 6;
        if (!lstrcmpA(a[i].key, wifi_key) || !on_a_bus(a[i].key))
            continue;
        wt_log("cable: adapter %s: %s", a[i].key, a[i].desc);
        h = tr_open(a[i].key);
        if (!h)
            continue;
        if (!is_wireless(h)) {
            if (tr_link(h, &link, &speed) == 0) {
                if (oid_request(h, 0, OID_802_3_CURRENT_ADDRESS, mac, &ml) != 0 || ml != 6)
                    ZeroMemory(mac, 6);
                lstrcpynA(desc, a[i].desc, desc_len);
                return h;
            }
            wt_log("  -> its driver does not say whether the cable is in");
        }
        tr_close(h);
    }
    return 0;
}
