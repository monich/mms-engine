/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define GLOG_MODULE_NAME mms_mtu_log

#include "mms_mtu.h"

#include <glib.h>

#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <net/if.h>

#include <linux/netlink.h>
#include <linux/rtnetlink.h>

#include <gutil_log.h>
#include <gutil_misc.h>

GLOG_MODULE_DEFINE("mms-mtu");

struct mms_mtu {
    int saved;
    int last;
    int limit;
    char* ifname;
    void* buf;
    int bufsize;
    GIOChannel* channel;
    guint io_watch;
    int fd;
};

static
int
mms_mtu_query(
    const char* ifname)
{
    int mtu = -1;

    if (ifname) {
        int fd = socket(PF_INET, SOCK_DGRAM, 0);

        if (fd >= 0) {
            struct ifreq ifr;

            memset(&ifr, 0, sizeof(ifr));
            strncpy(ifr.ifr_name, ifname, IFNAMSIZ);
            if (ioctl(fd, SIOCGIFMTU, &ifr) == 0) {
                mtu = ifr.ifr_mtu;
                GDEBUG("%s mtu %d", ifname, mtu);
            } else {
                GWARN("Failed to query MTU from %s", ifname);
            }
            close(fd);
        }
    }
    return mtu;
}

static
void
mms_mtu_apply(
    MMSMtu* self)
{
    int fd = socket(PF_INET, SOCK_DGRAM, 0);

    if (fd >= 0) {
        struct ifreq ifr;

        memset(&ifr, 0, sizeof(ifr));
        strncpy(ifr.ifr_name, self->ifname, IFNAMSIZ);
        if (ioctl(fd, SIOCGIFMTU, &ifr) < 0 || ifr.ifr_mtu > self->limit) {
            GDEBUG("%s mtu %d => %d", self->ifname, ifr.ifr_mtu, self->limit);
            ifr.ifr_mtu = self->limit;
            if (ioctl(fd, SIOCSIFMTU, &ifr) < 0) {
                GWARN("Failed to set MTU on %s", self->ifname);
            } else {
                self->last = self->limit;
            }
        }
        close(fd);
    }
}

static
void
mms_mtu_handle_rtattr(
    MMSMtu* self,
    const struct rtattr* rta,
    gsize len)
{
    int mtu = 0;
    const char *ifname = NULL;

    while (len > 0 && RTA_OK(rta, len) && (!mtu || !ifname)) {
        switch (rta->rta_type) {
        case IFLA_IFNAME:
            ifname = RTA_DATA(rta);
            break;
        case IFLA_MTU:
            mtu = *((int*)RTA_DATA(rta));
            break;
        }
        rta = RTA_NEXT(rta, len);
    }

    if (mtu > 0) {
        GDEBUG("%s %d", ifname, mtu);
        self->last = mtu;
        if (mtu > self->limit && !g_strcmp0(ifname, self->ifname)) {
            mms_mtu_apply(self);
        }
    }
}

static
void
mms_mtu_handle_ifinfomsg(
    MMSMtu* self,
    const struct ifinfomsg* ifi,
    gsize len)
{
    if (ifi->ifi_flags & IFF_UP) {
        const struct rtattr *rta = IFLA_RTA(ifi);

        mms_mtu_handle_rtattr(self, rta, len - ((char*)rta - (char*)ifi));
    }
}

static
void
mms_mtu_handle_nlmsg(
    MMSMtu* self,
    const struct nlmsghdr* hdr,
    gsize len)
{
    while (len > 0 && NLMSG_OK(hdr, len)) {
        if (hdr->nlmsg_type == RTM_NEWLINK) {
            mms_mtu_handle_ifinfomsg(self, NLMSG_DATA(hdr), IFLA_PAYLOAD(hdr));
        }
        hdr = NLMSG_NEXT(hdr, len);
    }
}

static
gboolean
mms_mtu_event(
    GIOChannel* ch,
    GIOCondition cond,
    gpointer data)
{
    MMSMtu* self = data;
    struct sockaddr_nl addr;
    socklen_t addrlen = sizeof(addr);
    ssize_t result = recvfrom(self->fd, self->buf, self->bufsize, 0,
        (struct sockaddr*) &addr, &addrlen);

    if (result > 0) {
        if (!addr.nl_pid) {
            mms_mtu_handle_nlmsg(self, self->buf, result);
        }
        return G_SOURCE_CONTINUE;
    } else if (result == 0 || errno == EINTR || errno == EAGAIN) {
        return G_SOURCE_CONTINUE;
    } else {
        GDEBUG("%s error %d", self->ifname, errno);
        self->io_watch = 0;
        return G_SOURCE_REMOVE;
    }
}

MMSMtu*
mms_mtu_new(
    const char* ifname,
    int limit)
{
    int mtu = mms_mtu_query(ifname);

    if (mtu > 0) {
        MMSMtu* self = g_new0(MMSMtu,1);

        self->saved = self->last = mtu;
        self->limit = limit;
        self->fd = socket(PF_NETLINK, SOCK_RAW, NETLINK_ROUTE);
        if (self->fd >= 0) {
            struct sockaddr_nl nl;

            memset(&nl, 0, sizeof(nl));
            nl.nl_pid = getpid();
            nl.nl_family = AF_NETLINK;
            nl.nl_groups = RTMGRP_IPV4_IFADDR | RTMGRP_IPV4_ROUTE |
                RTMGRP_IPV6_IFADDR | RTMGRP_IPV6_ROUTE | RTMGRP_LINK;

            if (bind(self->fd, (struct sockaddr*) &nl, sizeof(nl)) >= 0) {
                self->channel = g_io_channel_unix_new(self->fd);
                if (self->channel) {
                    g_io_channel_set_encoding(self->channel, NULL, NULL);
                    g_io_channel_set_buffered(self->channel, FALSE);

                    self->bufsize = 4096;
                    self->buf = g_malloc(self->bufsize);
                    self->ifname = g_strdup(ifname);
                    self->io_watch = g_io_add_watch(self->channel,
                        G_IO_IN | G_IO_NVAL | G_IO_HUP, mms_mtu_event, self);

                    mms_mtu_apply(self);
                    return self;
                }
            }
            close(self->fd);
        }
        g_free(self);
    }
    return NULL;
}

void
mms_mtu_free(
    MMSMtu *self)
{
    if (self) {
        if (self->last != self->saved) {
            int fd = socket(PF_INET, SOCK_DGRAM, 0);

            if (fd >= 0) {
                struct ifreq ifr;

                memset(&ifr, 0, sizeof(ifr));
                strncpy(ifr.ifr_name, self->ifname, IFNAMSIZ);
                ifr.ifr_mtu = self->saved;
                if (ioctl(fd, SIOCSIFMTU, &ifr) < 0) {
                    GDEBUG("Failed to restore MTU on %s", self->ifname);
                }
                close(fd);
            }
        }
        gutil_source_remove(self->io_watch);
        g_io_channel_shutdown(self->channel, TRUE, NULL);
        g_io_channel_unref(self->channel);
        close(self->fd);
        g_free(self->ifname);
        g_free(self->buf);
        g_free(self);
    }
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
