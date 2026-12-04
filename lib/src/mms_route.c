/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#define GLOG_MODULE_NAME mms_route_log

#include "mms_route.h"

#include <arpa/inet.h>
#include <net/route.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

#include <errno.h>
#include <string.h>
#include <unistd.h>

#include <gutil_log.h>

GLOG_MODULE_DEFINE("mms-route");

struct mms_route {
    int ref_count;
    char* netif;
    in_addr_t addr;
};

/* GHashTable(netif) => GHashTable(in_addr_t) => MMSRoute */
static GHashTable* mms_netif_routes = NULL;

static
MMSRoute*
mms_route_lookup(
    const char* netif,
    in_addr_t addr)
{
    if (mms_netif_routes && netif) {
        GHashTable* routes = g_hash_table_lookup(mms_netif_routes, netif);

        if (routes) {
            return g_hash_table_lookup(routes, GUINT_TO_POINTER(addr));
        }
    }
    return NULL;
}

static
struct rtentry*
mms_route_entry(
    struct rtentry* rt,
    const char* netif,
    in_addr_t addr)
{
    struct sockaddr_in in;

    memset(&in, 0, sizeof(in));
    memset(rt, 0, sizeof(*rt));

    rt->rt_flags = RTF_UP | RTF_HOST;
    rt->rt_dev = (char*) netif;

    in.sin_family = AF_INET;
    in.sin_addr.s_addr = addr;
    memcpy(&rt->rt_dst, &in, sizeof(in));

    in.sin_addr.s_addr = INADDR_ANY;
    memcpy(&rt->rt_gateway, &in, sizeof(in));
    memcpy(&rt->rt_genmask, &in, sizeof(in));
    return rt;
}

static
gboolean
mms_route_configure(
    int op,
    const char* netif,
    in_addr_t addr)
{
    gboolean ok = FALSE;
    int sk = socket(PF_INET, SOCK_DGRAM, 0);

    if (sk >= 0) {
        struct rtentry rt;

        ok = !ioctl(sk, op, mms_route_entry(&rt, netif, addr));
        close(sk);
    }
    return ok;
}
static
MMSRoute*
mms_route_create(
    const char* netif,
    in_addr_t addr)
{
    MMSRoute* route = g_new0(MMSRoute, 1);
    GHashTable* routes;

    route->ref_count = 1;
    route->addr = addr;
    route->netif = g_strdup(netif);

    if (!mms_netif_routes) {
        mms_netif_routes = g_hash_table_new_full(g_str_hash, g_str_equal,
            g_free, (GDestroyNotify) g_hash_table_unref);
    }

    routes = g_hash_table_lookup(mms_netif_routes, netif);
    if (!routes) {
        routes = g_hash_table_new(g_direct_hash, g_direct_equal);
        g_hash_table_insert(mms_netif_routes, g_strdup(netif), routes);
    }

    g_hash_table_insert(routes, GUINT_TO_POINTER(addr), route);
    return route;
}

static
void
mms_route_destroy(
    MMSRoute* route)
{
    if (mms_route_configure(SIOCDELRT, route->netif, route->addr)) {
        char str[INET_ADDRSTRLEN];

        GDEBUG("Removed host route for %s on %s",
            inet_ntop(AF_INET, &route->addr, str, sizeof(str)),
            route->netif);
    }

    /* Remove the route from our table */
    if (mms_netif_routes) {
        GHashTable* routes = g_hash_table_lookup(mms_netif_routes,
            route->netif);

        if (routes) {
            g_hash_table_remove(routes, GUINT_TO_POINTER(route->addr));
            if (g_hash_table_size(routes) == 0) {
                g_hash_table_remove(mms_netif_routes, route->netif);
            }
        }

        if (g_hash_table_size(mms_netif_routes) == 0) {
            g_hash_table_unref(mms_netif_routes);
            mms_netif_routes = NULL;
        }
    }

    g_free(route);
}

static
MMSRoute*
mms_route_new_in(
    const char* netif,
    in_addr_t addr)
{
    MMSRoute* route = NULL;

    if (netif && netif[0] && addr != INADDR_NONE) {
        char str[INET_ADDRSTRLEN];

        route = mms_route_lookup(netif, addr);
        if (route) {
            mms_route_ref(route);
        } else if (mms_route_configure(SIOCADDRT, netif, addr)) {
            GDEBUG("Added host route for %s on %s",
                inet_ntop(AF_INET, &addr, str, sizeof(str)), netif);
            route = mms_route_create(netif, addr);
        } else {
            GWARN("Failed to add host route for %s on %s: %s",
                inet_ntop(AF_INET, &addr, str, sizeof(str)), netif,
                strerror(errno));
        }
    }
    return route;
}

MMSRoute*
mms_route_new(
    const char* netif,
    GInetAddress* addr)
{
    /* Only IPv4 is supported atm */
    if (netif && netif[0] && addr) {
        if (g_inet_address_get_family(addr) == G_SOCKET_FAMILY_IPV4) {
            in_addr_t in;

            memcpy(&in, g_inet_address_to_bytes(addr), sizeof(in));
            return mms_route_new_in(netif, in);
        } else {
            gchar* str = g_inet_address_to_string(addr);

            GWARN("Can't make the host route for %s", str);
            g_free(str);
        }
    }
    return NULL;
}

MMSRoute*
mms_route_new2(
    const char* netif,
    const char* addr)
{
    /* Only IPv4 is supported atm */
    if (netif && netif[0] && addr && addr[0]) {
        in_addr_t in = inet_addr(addr);

        if (in != INADDR_NONE) {
            return mms_route_new_in(netif, in);
        } else {
            GWARN("Can't make the host route for %s", addr);
        }
    }
    return NULL;
}

MMSRoute*
mms_route_ref(
    MMSRoute* route)
{
    if (route) {
        route->ref_count++;
    }
    return route;
}

void
mms_route_unref(
    MMSRoute* route)
{
    if (route) {
        if (! --(route->ref_count)) {
            mms_route_destroy(route);
        }
    }
}

MMSRoute**
mms_routes_new(
    const char* netif,
    const char* const* addrs)
{
    if (netif && netif[0] && addrs) {
        GPtrArray* routes = NULL;
        const char* const* addr = addrs;

        while (*addr) {
            MMSRoute* route = mms_route_new2(netif, *addr++);

            if (route) {
                if (!routes) {
                    routes = g_ptr_array_new();
                }
                g_ptr_array_add(routes, route);
            }
        }

        if (routes) {
            /* mms_routes_free() expects a NULL-terminated array */
            g_ptr_array_add(routes, NULL);
            return (MMSRoute**) g_ptr_array_free(routes, FALSE);
        }
    }
    return NULL;
}

void
mms_routes_free(
    MMSRoute** routes)
{
    if (routes) {
        MMSRoute** ptr = routes;

        while (*ptr) {
            mms_route_unref(*ptr++);
        }
        g_free(routes);
    }
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
