/* transport.h - how wifi.c and eth.c reach the network drivers (implemented by vxdio.c
 * on top of W98NET.VXD): OID requests, raw frame send, EAPOL receive. */
#ifndef WT_TRANSPORT_H
#define WT_TRANSPORT_H

#include <windows.h>

/* returns 0 if the kernel helper (W98NET.VXD) is loaded */
int tr_load(void);
/* status text shown when tr_load fails */
extern const char *transport_missing_text;

/* find and open the wireless adapter (answers OID_802_11_SSID); fills its name
 * (the Class\Net key, e.g. "0003") and MAC. preferred: a Class\Net key to try
 * first, or NULL / "" to detect automatically; when it does not work the
 * others are tried, so compare name with preferred to see which was used. */
int tr_find_wireless(const char *preferred, char *name, int name_len, unsigned char mac[6]);

/* the network adapters Windows knows (HKLM\...\Class\Net) */
typedef struct {
    char key[16];           /* Class\Net key name */
    char desc[128];         /* DriverDesc */
    int looks_wireless;     /* the name suggests Wi-Fi */
} tr_adapter;
int tr_list_adapters(tr_adapter *out, int max);
/* DriverDesc of a Class\Net key ("" if unknown) */
void tr_adapter_desc(const char *key, char *desc, int len);

/* An open adapter. One thread at a time may make requests through a handle;
 * tr_receive may run beside them. Opening an adapter again gives the same one. */
typedef struct tr_handle tr_handle;
tr_handle *tr_open(const char *name);
void tr_close(tr_handle *h);

/* OID request; len in/out. Returns 0 on success. */
int tr_oid_get(tr_handle *h, DWORD oid, void *buf, DWORD *len);
int tr_oid_set(tr_handle *h, DWORD oid, const void *buf, DWORD len);

int tr_send(tr_handle *h, const void *frame, DWORD len);

/* The wired port, as its driver tells it: any Ethernet driver that answers
 * OID_GEN_MEDIA_CONNECT_STATUS. */
/* finds and opens it: a card on a bus (not Dial-Up or a VPN) that is not the
 * Wi-Fi adapter (its key, or "") and not wireless. NULL if there is none. */
tr_handle *tr_find_wired(const char *wifi_key, char *desc, int desc_len, unsigned char mac[6]);
/* link: 1 cable connected, 0 not. speed: Mbit/s, 0 unknown. Returns 0 on success. */
int tr_link(tr_handle *h, int *link, int *speed);

/* prepare a handle for receiving EAPOL (ethertype 0x888E) frames */
int tr_capture_eapol(tr_handle *h);
/* receive one waiting frame (polling): calls cb, returns 0; 1 = nothing waiting, -1 = error */
typedef void (*tr_frame_cb)(const unsigned char *frame, DWORD len, void *ctx);
int tr_receive(tr_handle *h, tr_frame_cb cb, void *ctx);

#endif
