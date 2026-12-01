/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2016 Jolla Ltd.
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

#define GLOG_MODULE_NAME mms_connman_log

#include "mms_engine_connman.h"
#include "mms_engine_connection.h"

#include "mms_lib_log.h"

#include <gofonoext_mm.h>
#include <gofono_simmgr.h>
#include <gofono_modem.h>
#include <gutil_log.h>

enum mm_event {
    MM_EVENT_VALID,
    MM_EVENT_VOICE_MODEM,
    MM_EVENT_COUNT
};

typedef MMSConnManClass MMSEngineConnManClass;
typedef struct mms_engine_connman {
    MMSConnMan cm;
    MMSConnection* conn;
    OfonoExtModemManager* mm;
    OfonoSimMgr* default_sim;
    gulong mm_event_id[MM_EVENT_COUNT];
    gulong conn_change_id;
} MMSEngineConnMan;

#define PARENT_CLASS mms_engine_connman_parent_class
#define THIS_TYPE mms_engine_connman_get_type()
#define THIS(obj) MMS_CONNMAN(obj)

G_DEFINE_TYPE(MMSEngineConnMan, mms_engine_connman, MMS_TYPE_CONNMAN)

#define MMS_INIT_TIMEOUT_MS (30*1000)

static
gboolean
mms_engine_connman_wait_timeout(
    gpointer data)
{
    g_main_loop_quit(data);
    return G_SOURCE_REMOVE;
}

static
void
mms_engine_connman_wait_valid_changed(
    OfonoExtModemManager* mm,
    void* data)
{
    if (mm->valid) {
        g_main_loop_quit(data);
    }
}

static
void
mms_engine_connman_check_default_sim(
    MMSEngineConnMan* self)
{
    const char* path = NULL;

    if (self->mm->valid && self->mm->voice_modem) {
        path = ofono_modem_path(self->mm->voice_modem);
    }
    if (g_strcmp0(path, ofono_simmgr_path(self->default_sim))) {
        ofono_simmgr_unref(self->default_sim);
        if (path) {
            GDEBUG("Default SIM at %s", path);
            self->default_sim = ofono_simmgr_new(path);
        } else {
            GDEBUG("No default SIM");
            self->default_sim = NULL;
        }
    }
}

static
void
mms_engine_connman_check_default_sim_cb(
    OfonoExtModemManager* mm,
    void* data)
{
    mms_engine_connman_check_default_sim(THIS(data));
}

/**
 * Checks if OfonoExtModemManager is initialized and waits up to
 * MMS_INIT_TIMEOUT_SEC if necessary.
 */
static
gboolean
mms_engine_connman_mm_valid(
    MMSEngineConnMan* self)
{
    if (self->mm->valid) {
        return TRUE;
    } else {
        /* That shouldn't take long */
        GMainLoop* loop = g_main_loop_new(NULL, TRUE);
        guint timeout_id = g_timeout_add(MMS_INIT_TIMEOUT_MS,
            mms_engine_connman_wait_timeout, loop);
        gulong valid_id = ofonoext_mm_add_valid_changed_handler(self->mm,
            mms_engine_connman_wait_valid_changed, loop);

        g_main_loop_run(loop);
        g_main_loop_unref(loop);
        g_source_remove(timeout_id);
        ofonoext_mm_remove_handler(self->mm, valid_id);
        return self->mm->valid;
    }
}

/**
 * Returns IMSI of the default (voice) SIM
 */
static
char*
mms_engine_connman_default_imsi(
    MMSConnMan* cm)
{
    MMSEngineConnMan* self = THIS(cm);

    if (mms_engine_connman_mm_valid(self) && self->default_sim &&
        ofono_simmgr_wait_valid(self->default_sim, MMS_INIT_TIMEOUT_MS, 0) &&
        self->default_sim /* Check it again */ &&
        self->default_sim->imsi) {
        GDEBUG("Default IMSI %s", self->default_sim->imsi);
        return g_strdup(self->default_sim->imsi);
    }
    GDEBUG("No default IMSI");
    return NULL;
}

/**
 * MMSConnection destroy notification.
 */
static
void
mms_engine_connman_connection_weak_ref_notify(
    gpointer arg,
    GObject* connection)
{
    MMSEngineConnMan* self = THIS(arg);

    GASSERT(MMS_CONNECTION(connection) == self->conn);
    GVERBOSE_("%p", connection);
    self->conn_change_id = 0;
    self->conn = NULL;
}

/**
 * Drop current MMSConnection.
 */
static
void
mms_engine_connman_drop_connection(
    MMSEngineConnMan* self)
{
    if (self->conn) {
        GVERBOSE_("%p", self->conn);
        mms_connection_remove_handler(self->conn, self->conn_change_id);
        self->conn_change_id = 0;
        g_object_weak_unref(G_OBJECT(self->conn),
            mms_engine_connman_connection_weak_ref_notify, self);
        self->conn = NULL;
    }
}

/**
 * MMSConnection state change notification.
 */
static
void
mms_engine_connman_connection_state_changed(
    MMSConnection* connection,
    void* arg)
{
    MMSEngineConnMan* self = THIS(arg);

    GASSERT(connection == self->conn);
    if (self->conn && !mms_connection_is_active(self->conn)) {
        mms_engine_connman_drop_connection(self);
    }
}

/**
 * Creates a new connection or returns the reference to an aready active one.
 * The caller must release the reference. Returns NULL if the modem is offline
 * and the network task should fail immediately.
 */
static
MMSConnection*
mms_engine_connman_open_connection(
    MMSConnMan* cm,
    const char* imsi,
    MMS_CONNECTION_TYPE type)
{
    MMSEngineConnMan* self = THIS(cm);

    if (self->conn) {
        if (!g_strcmp0(self->conn->imsi, imsi)) {
            return mms_connection_ref(self->conn);
        } else {
            mms_engine_connman_drop_connection(self);
        }
    }
    self->conn = mms_engine_connection_new(cm, imsi, type);
    self->conn_change_id = mms_connection_add_state_change_handler(self->conn,
        mms_engine_connman_connection_state_changed, self);
    GASSERT(mms_connection_is_active(self->conn));
    g_object_weak_ref(G_OBJECT(self->conn),
        mms_engine_connman_connection_weak_ref_notify, self);
    return self->conn;
}

/**
 * Creates connection manager
 */
MMSConnMan*
mms_engine_connman_new()
{
    return g_object_new(THIS_TYPE, NULL);
}

/**
 * First stage of deinitialization (release all references).
 * May be called more than once in the lifetime of the object.
 */
static
void
mms_engine_connman_dispose(
    GObject* object)
{
    MMSEngineConnMan* self = THIS(object);

    if (self->default_sim) {
        ofono_simmgr_unref(self->default_sim);
        self->default_sim = NULL;
    }
    mms_engine_connman_drop_connection(self);
    ofonoext_mm_remove_all_handlers(self->mm, self->mm_event_id);
    G_OBJECT_CLASS(PARENT_CLASS)->dispose(object);
}

/**
 * Final stage of deinitialization
 */
static
void
mms_engine_connman_finalize(
    GObject* object)
{
    MMSEngineConnMan* self = THIS(object);

    GVERBOSE_("");
    ofonoext_mm_unref(self->mm);
    G_OBJECT_CLASS(PARENT_CLASS)->finalize(object);
}

/**
 * Per class initializer
 */
static
void
mms_engine_connman_class_init(
    MMSEngineConnManClass* klass)
{
    GObjectClass* object_class = G_OBJECT_CLASS(klass);

    klass->fn_default_imsi = mms_engine_connman_default_imsi;
    klass->fn_open_connection = mms_engine_connman_open_connection;
    object_class->dispose = mms_engine_connman_dispose;
    object_class->finalize = mms_engine_connman_finalize;
}

/**
 * Per instance initializer
 */
static
void
mms_engine_connman_init(
    MMSEngineConnMan* self)
{
    GVERBOSE_("");
    self->mm = ofonoext_mm_new();
    self->mm_event_id[MM_EVENT_VALID] =
        ofonoext_mm_add_valid_changed_handler(self->mm,
            mms_engine_connman_check_default_sim_cb, self);
    self->mm_event_id[MM_EVENT_VOICE_MODEM] =
        ofonoext_mm_add_voice_modem_changed_handler(self->mm,
            mms_engine_connman_check_default_sim_cb, self);
    mms_engine_connman_check_default_sim(self);
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
