/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: arpa/inet.h natively, in plain C (cc65's has 6502 assembly in its macros). The 65816 is little-endian,
** network order big-endian, so each swaps its bytes.
*/
#ifndef _ARPA_INET_H
#define _ARPA_INET_H

int ntohs (int val);
int htons (int val);
long ntohl (long val);
long htonl (long val);

#endif
