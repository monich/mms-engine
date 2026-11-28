/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2016-2020 Jolla Ltd.
 * Copyright (C) 2019 Open Mobile Platform LLC.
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

#define GLOG_MODULE_NAME mms_transfer_list_log
#define GLIB_DISABLE_DEPRECATION_WARNINGS

#include "mms_engine_transfer_list.h"
#include "mms_engine_transfer.h"

#include <gutil_log.h>
#include <gutil_misc.h>

#include <dbusaccess_peer.h>
#include <dbusaccess_policy.h>

/* Generated code */
#include "org.nemomobile.MmsEngine.TransferList.h"

/* D-Bus interface */
#define MMS_TRANSFER_INTERFACE "org.nemomobile.MmsEngine.Transfer"
#define MMS_TRANSFER_SIGNAL_SEND_PROGRESS_CHANGED "SendProgressChanged"
#define MMS_TRANSFER_SIGNAL_RECEIVE_PROGRESS_CHANGED "ReceiveProgressChanged"
#define MMS_TRANSFER_SIGNAL_FINISHED "Finished"

/* Class definition */

enum mms_engine_transfer_methods {
    #define MMS_TRANSFER_METHOD_(ID,id,sig) MMS_TRANSFER_METHOD_##ID,
    MMS_ENGINE_TRANSFER_METHODS(MMS_TRANSFER_METHOD_)
    #undef MMS_TRANSFER_METHOD_
    MMS_TRANSFER_METHOD_COUNT
};

typedef enum mms_transfer_flags {
    MMS_TRANSFER_FLAG_NONE = 0x00,
    MMS_TRANSFER_FLAG_SEND_UPDATES_ENABLED = 0x01,
    MMS_TRANSFER_FLAG_RECEIVE_UPDATES_ENABLED = 0x02,
    MMS_TRANSFER_FLAG_FINISHED = 0x10 /* Internal flag */
} MMS_TRANSFER_FLAGS;

typedef GObjectClass MMSEngineTransferClass;
struct mms_engine_transfer_priv {
    char* id;
    char* type;
    char* path;
    GDBusConnection* bus;
    OrgNemomobileMmsEngineTransfer* skeleton;
    gulong proxy_signal_id[MMS_TRANSFER_METHOD_COUNT];
    DA_BUS da_bus;
    DAPolicy* dbus_access;
    GHashTable* clients;
    guint last_update_cookie;
    MMS_TRANSFER_FLAGS flags;
    guint bytes_sent;
    guint bytes_to_send;
    guint bytes_received;
    guint bytes_to_receive;
};

typedef struct mms_engine_transfer_client {
    gulong watch_id;
    GHashTable* requests;
    MMS_TRANSFER_FLAGS flags;
} MMSEngineTransferClient;

#define THIS_TYPE MMS_TYPE_ENGINE_TRANSFER
#define THIS(obj) MMS_ENGINE_TRANSFER(obj)

G_DEFINE_TYPE(MMSEngineTransfer, mms_engine_transfer, G_TYPE_OBJECT)

#define MMS_ENGINE_TRANSFER_INTERFACE_VERSION (1)

/*
 * Sends signals only to registered clients. That's not much of an overhead
 * because there's usually no more than one client (i.e. Messages app).
 */
static
void
mms_engine_transfer_emit_signal(
    MMSEngineTransfer* self,
    MMS_TRANSFER_FLAGS flags,
    const char* signal,
    GVariant* args)  /* floating */
{
    MMSEngineTransferPriv* priv = self->priv;

    g_variant_ref_sink(args);
    if (priv->clients && g_hash_table_size(priv->clients)) {
        gpointer key, value;
        GHashTableIter it;

        g_hash_table_iter_init(&it, priv->clients);
        while (g_hash_table_iter_next(&it, &key, &value)) {
            const char* dest = key;
            MMSEngineTransferClient* client = value;

            if (client->flags & flags) {
                GError* error = NULL;
                GDBusMessage* message = g_dbus_message_new_signal(
                    g_dbus_interface_skeleton_get_object_path
                    (G_DBUS_INTERFACE_SKELETON(priv->skeleton)),
                    MMS_TRANSFER_INTERFACE, signal);

                g_dbus_message_set_body(message, args);
                g_dbus_message_set_destination(message, dest);
                g_dbus_connection_send_message(priv->bus, message,
                    G_DBUS_SEND_MESSAGE_FLAGS_NONE, NULL, &error);
                g_object_unref(message);
                if (error) {
                    GERR("%s => %s failed: %s", signal, dest, error->message);
                    g_error_free(error);
                }
            }
        }
    }
    g_variant_unref(args);
}

void
mms_engine_transfer_send_progress(
    MMSEngineTransfer* self,
    guint sent,
    guint total)
{
    MMSEngineTransferPriv* priv = self->priv;

    if (priv->bytes_sent != sent ||
        priv->bytes_to_send != total) {
        priv->bytes_sent = sent;
        priv->bytes_to_send = total;
        if (priv->flags & MMS_TRANSFER_FLAG_SEND_UPDATES_ENABLED) {
            mms_engine_transfer_emit_signal(self,
                MMS_TRANSFER_FLAG_SEND_UPDATES_ENABLED,
                MMS_TRANSFER_SIGNAL_SEND_PROGRESS_CHANGED,
                g_variant_new("(uu)", sent, total));
        }
    }
}

void
mms_engine_transfer_receive_progress(
    MMSEngineTransfer* self,
    guint received,
    guint total)
{
    MMSEngineTransferPriv* priv = self->priv;

    if (priv->bytes_received != received ||
        priv->bytes_to_receive != total) {
        priv->bytes_received = received;
        priv->bytes_to_receive = total;
        if (priv->flags & MMS_TRANSFER_FLAG_RECEIVE_UPDATES_ENABLED) {
            mms_engine_transfer_emit_signal(self,
                MMS_TRANSFER_FLAG_RECEIVE_UPDATES_ENABLED,
                MMS_TRANSFER_SIGNAL_RECEIVE_PROGRESS_CHANGED,
                g_variant_new("(uu)", received, total));
        }
    }
}

void
mms_engine_transfer_finished(
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;

    if (priv->flags & MMS_TRANSFER_FLAG_FINISHED) {
        mms_engine_transfer_emit_signal(self,
            MMS_TRANSFER_FLAG_FINISHED,
            MMS_TRANSFER_SIGNAL_FINISHED,
            g_variant_new("()"));
    }
}

static
void
mms_engine_transfer_client_destroy(
    gpointer data)
{
    MMSEngineTransferClient* client = data;

    g_bus_unwatch_name(client->watch_id);
    g_hash_table_destroy(client->requests);
    g_slice_free1(sizeof(*client), client);
}

static
void
mms_engine_transfer_update_flags(
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;
    MMS_TRANSFER_FLAGS flags = 0;

    if (g_hash_table_size(priv->clients)) {
        gpointer value;
        GHashTableIter it;

        g_hash_table_iter_init(&it, priv->clients);
        while (g_hash_table_iter_next(&it, NULL, &value)) {
            flags |= ((MMSEngineTransferClient*)value)->flags;
        }
    }
    if (priv->flags != flags) {
        priv->flags = flags;
        GDEBUG("Update flags => 0x%02x", priv->flags);
    }
}

static
void
mms_engine_transfer_client_vanished(
    GDBusConnection* bus,
    const gchar* name,
    gpointer user_data)
{
    MMSEngineTransfer* self = THIS(user_data);
    MMSEngineTransferPriv* priv = self->priv;

    GDEBUG("Client '%s' has disappeared", name);
    g_hash_table_remove(priv->clients, name);
    mms_engine_transfer_update_flags(self);
}

static
gboolean
mms_engine_transfer_access_allowed(
    MMSEngineTransferPriv* priv,
    GDBusMethodInvocation* call,
    MMS_TRANSFER_ACTION action)
{
    const char* sender = g_dbus_method_invocation_get_sender(call);
    DAPeer* peer = da_peer_get(priv->da_bus, sender);

    if (peer && da_policy_check(priv->dbus_access, &peer->cred, action, 0,
        DA_ACCESS_ALLOW) == DA_ACCESS_ALLOW) {
        return TRUE;
    } else {
        const char* iface = g_dbus_method_invocation_get_interface_name(call);
        const char* method = g_dbus_method_invocation_get_method_name(call);

        GWARN("Client %s is not allowed to call %s.%s", sender, iface, method);
        g_dbus_method_invocation_return_error(call, G_DBUS_ERROR,
            G_DBUS_ERROR_FAILED, "Client %s is not allowed to call %s.%s",
            sender, iface, method);
        return FALSE;
    }
}

/* org.nemomobile.MmsEngine.Transfer.GetAll */
static
gboolean
mms_engine_transfer_handle_get_all(
    OrgNemomobileMmsEngineTransfer* proxy,
    GDBusMethodInvocation* call,
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;

    /*
     * mms_engine_transfer_access_allowed() completes the call if access
     * is denied.
     */
    if (mms_engine_transfer_access_allowed(priv, call,
        MMS_TRANSFER_ACTION_GET_ALL)) {
        org_nemomobile_mms_engine_transfer_complete_get_all(proxy, call,
            MMS_ENGINE_TRANSFER_INTERFACE_VERSION,
            priv->bytes_sent,
            priv->bytes_to_send,
            priv->bytes_received,
            priv->bytes_to_receive);
    }
    return TRUE;
}

/* org.nemomobile.MmsEngine.Transfer.EnableUpdates */
static
gboolean
mms_engine_transfer_handle_enable_updates(
    OrgNemomobileMmsEngineTransfer* proxy,
    GDBusMethodInvocation* call,
    guint flags,
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;

    if (!mms_engine_transfer_access_allowed(priv, call,
        MMS_TRANSFER_ACTION_ENABLE_UPDATES)) {
        /* mms_engine_transfer_access_allowed() has completes the call */
    } else if (flags) {
        guint cookie = 0;
        MMSEngineTransferClient* client = NULL;
        const char* sender = g_dbus_method_invocation_get_sender(call);

        /* All registered clients get "Finished" signal */
        flags |= MMS_TRANSFER_FLAG_FINISHED;
        cookie = ++(priv->last_update_cookie);
        GVERBOSE_("%s %u -> 0x%02x", sender, cookie, flags);

        /* Create client context if necessary */
        if (priv->clients) {
            client = g_hash_table_lookup(priv->clients, sender);
        } else {
            priv->clients = g_hash_table_new_full(g_str_hash, g_str_equal,
                g_free, mms_engine_transfer_client_destroy);
        }
        if (!client) {
            client = g_slice_new0(MMSEngineTransferClient);
            client->requests = g_hash_table_new(g_direct_hash,g_direct_equal);
            client->watch_id = g_bus_watch_name_on_connection(priv->bus,
                sender, G_BUS_NAME_WATCHER_FLAGS_NONE, NULL,
                mms_engine_transfer_client_vanished, self, NULL);
            g_hash_table_insert(priv->clients, g_strdup(sender), client);
        }

        client->flags |= flags;
        g_hash_table_insert(client->requests, GINT_TO_POINTER(cookie),
            GINT_TO_POINTER(flags));
        if ((priv->flags & flags) != flags) {
            priv->flags |= flags;
            GDEBUG("Update flags => 0x%02x", priv->flags);
        }
        org_nemomobile_mms_engine_transfer_complete_enable_updates
            (proxy, call, cookie);
    } else {
        GWARN("Client provided no update flags!");
        org_nemomobile_mms_engine_transfer_complete_enable_updates
            (proxy, call, 0);
    }
    return TRUE;
}

/* org.nemomobile.MmsEngine.Transfer.DisableUpdates */
static
gboolean
mms_engine_transfer_handle_disable_updates(
    OrgNemomobileMmsEngineTransfer* proxy,
    GDBusMethodInvocation* call,
    guint cookie,
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;

    /*
     * mms_engine_transfer_access_allowed() completes the call if access
     * is denied.
     */
    if (mms_engine_transfer_access_allowed(priv, call,
        MMS_TRANSFER_ACTION_DISABLE_UPDATES)) {
        MMSEngineTransferClient* client = NULL;
        const char* sender = g_dbus_method_invocation_get_sender(call);

        GVERBOSE_("%s %u", sender, cookie);
        if (priv->clients) {
            client = g_hash_table_lookup(priv->clients, sender);
        }
        if (client) {
            gpointer value;
            GHashTableIter it;

            /* Update client flags */
            client->flags = 0;
            g_hash_table_remove(client->requests, GINT_TO_POINTER(cookie));
            g_hash_table_iter_init(&it, client->requests);
            while (g_hash_table_iter_next(&it, NULL, &value)) {
                client->flags |= GPOINTER_TO_INT(value);
            }
            mms_engine_transfer_update_flags(self);
        }
        org_nemomobile_mms_engine_transfer_complete_disable_updates
            (proxy, call);
    }
    return TRUE;
}

/* org.nemomobile.MmsEngine.Transfer.GetInterfaceVersion */
static
gboolean
mms_engine_transfer_handle_get_interface_version(
    OrgNemomobileMmsEngineTransfer* proxy,
    GDBusMethodInvocation* call,
    MMSEngineTransfer* self)
{
    /*
     * mms_engine_transfer_access_allowed() completes the call if access
     * is denied.
     */
    if (mms_engine_transfer_access_allowed(self->priv, call,
        MMS_TRANSFER_ACTION_GET_INTERFACE_VERSION)) {
        org_nemomobile_mms_engine_transfer_complete_get_interface_version
            (proxy, call, MMS_ENGINE_TRANSFER_INTERFACE_VERSION);
    }
    return TRUE;
}

/* org.nemomobile.MmsEngine.Transfer.GetSendProgress */
static
gboolean
mms_engine_transfer_handle_get_send_progress(
    OrgNemomobileMmsEngineTransfer* proxy,
    GDBusMethodInvocation* call,
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;

    /*
     * mms_engine_transfer_access_allowed() completes the call if access
     * is denied.
     */
    if (mms_engine_transfer_access_allowed(priv, call,
        MMS_TRANSFER_ACTION_GET_SEND_PROGRESS)) {
        org_nemomobile_mms_engine_transfer_complete_get_send_progress
            (proxy, call, priv->bytes_sent, priv->bytes_to_send);
    }
    return TRUE;
}

/* org.nemomobile.MmsEngine.Transfer.GetReceiveProgress */
static
gboolean
mms_engine_transfer_handle_get_receive_progress(
    OrgNemomobileMmsEngineTransfer* proxy,
    GDBusMethodInvocation* call,
    MMSEngineTransfer* self)
{
    MMSEngineTransferPriv* priv = self->priv;

    /*
     * mms_engine_transfer_access_allowed() completes the call if access
     * is denied.
     */
    if (mms_engine_transfer_access_allowed(priv, call,
        MMS_TRANSFER_ACTION_GET_RECEIVE_PROGRESS)) {
        org_nemomobile_mms_engine_transfer_complete_get_receive_progress
            (proxy, call, priv->bytes_received, priv->bytes_to_receive);
    }
    return TRUE;
}

MMSEngineTransfer*
mms_engine_transfer_new(
    GDBusConnection* bus,
    DA_BUS da_bus,
    DAPolicy* access,
    const char* id,
    const char* type)
{
    MMSEngineTransfer* self = g_object_new(THIS_TYPE, NULL);
    MMSEngineTransferPriv* priv = self->priv;
    GError* error = NULL;

    self->key.id = priv->id = g_strdup(id);
    self->key.type = priv->type = g_strdup(type);
    self->path = priv->path = g_strconcat("/msg/", id, "/", type, NULL);
    priv->bus = g_object_ref(bus);
    priv->da_bus = da_bus;
    priv->dbus_access = da_policy_ref(access);
    priv->skeleton = org_nemomobile_mms_engine_transfer_skeleton_new();

    #define MMS_TRANSFER_METHOD_(ID,id,sig) \
    priv->proxy_signal_id[MMS_TRANSFER_METHOD_##ID] = \
        g_signal_connect(priv->skeleton, "handle-" sig, \
        G_CALLBACK(mms_engine_transfer_handle_##id), self);
    MMS_ENGINE_TRANSFER_METHODS(MMS_TRANSFER_METHOD_)
    #undef MMS_TRANSFER_METHOD_

    if (!g_dbus_interface_skeleton_export(
        G_DBUS_INTERFACE_SKELETON(priv->skeleton),
        priv->bus, priv->path, &error)) {
        GERR("%s", GERRMSG(error));
        g_error_free(error);
    }
    return self;
}

/**
 * Final stage of deinitialization
 */
static
void
mms_engine_transfer_finalize(
    GObject* object)
{
    MMSEngineTransfer* self = THIS(object);
    MMSEngineTransferPriv* priv = self->priv;

    if (priv->clients) {
        g_hash_table_destroy(priv->clients);
    }
    if (priv->skeleton) {
        g_dbus_interface_skeleton_unexport(
            G_DBUS_INTERFACE_SKELETON(priv->skeleton));
        gutil_disconnect_handlers(priv->skeleton, priv->proxy_signal_id,
            G_N_ELEMENTS(priv->proxy_signal_id));
        g_object_unref(priv->skeleton);
    }
    gutil_object_unref(priv->bus);
    g_free(priv->id);
    g_free(priv->type);
    g_free(priv->path);
    da_policy_unref(priv->dbus_access);
    G_OBJECT_CLASS(mms_engine_transfer_parent_class)->finalize(object);
}

/**
 * Per instance initializer
 */
static
void
mms_engine_transfer_init(
    MMSEngineTransfer* self)
{
    self->priv = G_TYPE_INSTANCE_GET_PRIVATE(self, THIS_TYPE,
        MMSEngineTransferPriv);
}

/**
 * Per class initializer
 */
static
void
mms_engine_transfer_class_init(
    MMSEngineTransferClass* klass)
{
    g_type_class_add_private(klass, sizeof(MMSEngineTransferPriv));
    G_OBJECT_CLASS(klass)->finalize = mms_engine_transfer_finalize;
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
