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

#include "mms_resolver.h"

#include <ares.h>

#include <gutil_log.h>
#include <gutil_macros.h>
#include <gutil_misc.h>

/* C-ARES bases resolver integrated with the GLib event loop */

typedef struct mms_resolver_source {
    GSource source;
    ares_channel channel;
    GHashTable* fds;
    MMSResolverCallback user_cb;
    gpointer user_data;
} MMSResolverSource;

static
MMSResolverSource*
mms_resolver_cast(
    GSource* source)
{
    return G_CAST(source, MMSResolverSource, source);
}

static
void
mms_resolver_callback(
    void* arg,
    int status,
    int timeouts,
    struct ares_addrinfo *result)
{
    MMSResolverSource* res = arg;
    GInetAddress* ia4 = NULL;
    GInetAddress* ia6 = NULL;

    if (status == ARES_SUCCESS) {
        struct ares_addrinfo_node* node;

        for (node = result->nodes; node; node = node->ai_next) {
            if (node->ai_family == AF_INET) {
                struct sockaddr_in* sin = (struct sockaddr_in*)
                    node->ai_addr;

                ia4 = g_inet_address_new_from_bytes((void*) &sin->sin_addr,
                    G_SOCKET_FAMILY_IPV4);
                /* We prefer the IPv4 address */
                break;
           } else if (node->ai_family == AF_INET6 && !ia6) {
                struct sockaddr_in6* sin6 = (struct sockaddr_in6*)
                    node->ai_addr;

                ia6 = g_inet_address_new_from_bytes((void*) &sin6->sin6_addr,
                    G_SOCKET_FAMILY_IPV6);
                /* and contninue looking for the IPv4 address */
            }
        }
    }

    ares_freeaddrinfo(result);
    if (res->user_cb) {
        res->user_cb(ia4 ? ia4 : ia6, res->user_data);
    }
    if (!g_source_is_destroyed(&res->source)) {
        g_source_destroy(&res->source);
    }
    gutil_object_unref(ia4);
    gutil_object_unref(ia6);
}

static
void
mms_resolver_sock_state_cb(
    void* data,
    ares_socket_t fd,
    int readable,
    int writable)
{
    MMSResolverSource* res = (MMSResolverSource*) data;
    gpointer tag = g_hash_table_lookup(res->fds, GINT_TO_POINTER(fd));

    if (readable || writable) {
        GIOCondition cond = G_IO_ERR | G_IO_HUP;

        if (readable) cond |= G_IO_IN;
        if (writable) cond |= G_IO_OUT;
        if (tag) {
            g_source_modify_unix_fd(&res->source, tag, cond);
        } else {
            tag = g_source_add_unix_fd(&res->source, fd, cond);
            g_hash_table_insert(res->fds, GINT_TO_POINTER(fd), tag);
        }
    } else if (tag) {
        g_source_remove_unix_fd(&res->source, tag);
        g_hash_table_remove(res->fds, GINT_TO_POINTER(fd));
    }
}

static
gboolean
mms_resolver_prepare(
    GSource* source,
    gint* timeout)
{
    MMSResolverSource* res = mms_resolver_cast(source);
    struct timeval tv;

    if (ares_timeout(res->channel, NULL, &tv) != NULL) {
        *timeout = (tv.tv_sec * 1000) + (tv.tv_usec / 1000);
        if (*timeout == 0 && tv.tv_usec > 0) {
            *timeout = 1;
        }
    } else {
        *timeout = -1;
    }
    return (*timeout == 0);
}

static
gboolean
mms_resolver_dispatch(
    GSource* source,
    GSourceFunc callback,
    gpointer user_data)
{
    MMSResolverSource* res = mms_resolver_cast(source);
    GHashTableIter it;
    gpointer key, value;

    g_hash_table_iter_init(&it, res->fds);
    while (g_hash_table_iter_next(&it, &key, &value)) {
        ares_socket_t fd = GPOINTER_TO_INT(key);
        GIOCondition io = g_source_query_unix_fd(source, value);

        if (io) {
            ares_process_fd(res->channel,
                (io & (G_IO_IN | G_IO_ERR | G_IO_HUP)) ? fd : ARES_SOCKET_BAD,
                (io & (G_IO_OUT | G_IO_ERR)) ? fd : ARES_SOCKET_BAD);
            return G_SOURCE_CONTINUE;
        }
    }

    ares_process_fd(res->channel, ARES_SOCKET_BAD, ARES_SOCKET_BAD);
    return G_SOURCE_CONTINUE;
}

static
void
mms_resolver_finalize(
    GSource* source)
{
    MMSResolverSource* res = mms_resolver_cast(source);

    /* ares_destroy() completes pending queries with ARES_EDESTRUCTION */
    res->user_cb = NULL;
    if (res->channel) {
        ares_destroy(res->channel);
    }
    g_hash_table_destroy(res->fds);
}

static
MMSResolverSource*
mms_resolver_source_new(
    const char* name,
    const char* const* dnses,
    MMSResolverCallback user_cb,
    gpointer user_data)
{
    static GSourceFuncs source_funcs = {
        .prepare  = mms_resolver_prepare,
        .dispatch = mms_resolver_dispatch,
        .finalize = mms_resolver_finalize,
    };

    GSource* source = g_source_new(&source_funcs, sizeof(MMSResolverSource));
    MMSResolverSource* res = (MMSResolverSource*) source;
    struct ares_options opts;

    res->fds = g_hash_table_new(g_direct_hash, g_direct_equal);
    res->user_cb = user_cb;
    res->user_data = user_data;

    memset(&opts, 0, sizeof(opts));
    opts.sock_state_cb = mms_resolver_sock_state_cb;
    opts.sock_state_cb_data = res;

    if (ares_init_options(&res->channel, &opts, ARES_OPT_SOCK_STATE_CB) ==
        ARES_SUCCESS) {
        char* csv = g_strjoinv(",", (char**) dnses);

        ares_set_servers_ports_csv(res->channel, csv);
        g_free(csv);
        return res;
    } else {
        GWARN("Failed to initialize the resolver");
        g_source_unref(source);
        return NULL;
    }
}

guint
mms_resolver_resolve(
    const char* name,
    const char* const* dnses,
    MMSResolverCallback cb,
    gpointer data)
{
    MMSResolverSource* res = mms_resolver_source_new(name, dnses, cb, data);

    if (res) {
        GSource* source = &res->source;
        guint id = g_source_attach(source, NULL);

        ares_getaddrinfo(res->channel, name, NULL, NULL,
            mms_resolver_callback, res);

        /*
         * ares_getaddrinfo can invoke the callback synchronously which
         * destroys the source and invalidates its id. Let the caller to
         * tell a failure from the synchronous completion.
         */
        if (g_source_is_destroyed(source)) {
            id = 0;
        }
        g_source_unref(source);
        return id;
    } else {
        return 0;
    }
}

void
mms_resolver_init()
{
    ares_library_init(ARES_LIB_INIT_ALL);
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
