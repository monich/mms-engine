/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2013-2019 Jolla Ltd.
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

#define GLOG_MODULE_NAME mms_connman_log

#include "mms_connman.h"

#include <gutil_log.h>

GLOG_MODULE_DEFINE("mms-connman");

#define THIS_TYPE MMS_TYPE_CONNMAN
#define THIS(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, THIS_TYPE, MMSConnMan)
#define GET_THIS_CLASS(obj) G_TYPE_INSTANCE_GET_CLASS(obj, \
        THIS_TYPE, MMSConnManClass)
#define PARENT_CLASS mms_connman_parent_class

G_DEFINE_ABSTRACT_TYPE(MMSConnMan, mms_connman, G_TYPE_OBJECT)

enum {
    MMS_CONNMAN_SIGNAL_DONE,
    MMS_CONNMAN_SIGNAL_COUNT
};

#define MMS_CONNMAN_SIGNAL_DONE_NAME "connman-done"

static guint mms_connman_sig[MMS_CONNMAN_SIGNAL_COUNT] = { 0 };

MMSConnMan*
mms_connman_ref(
    MMSConnMan* self)
{
    if (self) g_object_ref(THIS(self));
    return self;
}

void
mms_connman_unref(
    MMSConnMan* self)
{
    if (self) g_object_unref(THIS(self));
}

gulong
mms_connman_add_done_callback(
    MMSConnMan* self,
    mms_connman_event_fn fn,
    void* param)
{
    if (self && fn) {
        return g_signal_connect_data(self, MMS_CONNMAN_SIGNAL_DONE_NAME,
            G_CALLBACK(fn), param, NULL, 0);
    }
    return 0;
}

void
mms_connman_remove_callback(
    MMSConnMan* self,
    gulong handler_id)
{
    if (self && handler_id) g_signal_handler_disconnect(self, handler_id);
}

static
void
mms_connman_finalize(
    GObject* object)
{
    GASSERT(!THIS(object)->busy);
    G_OBJECT_CLASS(PARENT_CLASS)->finalize(object);
}

/**
 * Per class initializer
 */
static
void
mms_connman_class_init(
    MMSConnManClass* klass)
{
    G_OBJECT_CLASS(klass)->finalize = mms_connman_finalize;
    mms_connman_sig[MMS_CONNMAN_SIGNAL_DONE] =
        g_signal_new(MMS_CONNMAN_SIGNAL_DONE_NAME,
            G_OBJECT_CLASS_TYPE(klass), G_SIGNAL_RUN_FIRST,
            0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

/**
 * Per instance initializer
 */
static
void
mms_connman_init(
    MMSConnMan* self)
{
}

/**
 * Returns default (first available) IMSI or NULL if SIM is not present
 * or not configured. Caller must g_free() the returned string.
 */
char*
mms_connman_default_imsi(
    MMSConnMan* self)
{
    if (self) {
        MMSConnManClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_default_imsi) {
            return klass->fn_default_imsi(self);
        }
    }
    return NULL;
}

/**
 * Creates a new connection or returns the reference to an aready active one.
 * The caller must release the reference.
 */
MMSConnection*
mms_connman_open_connection(
    MMSConnMan* self,
    const char* imsi,
    MMS_CONNECTION_TYPE type)
{
    if (self) {
        MMSConnManClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_open_connection) {
            return klass->fn_open_connection(self, imsi, type);
        }
    }
    return NULL;
}

void
mms_connman_busy_update(
    MMSConnMan* self,
    int change)
{
    GASSERT(change);
    if (self && change) {
        self->busy += change;
        GVERBOSE("busy count %d", self->busy);
        GASSERT(self->busy >= 0);
        if (self->busy < 1) {
            g_signal_emit(self, mms_connman_sig[MMS_CONNMAN_SIGNAL_DONE], 0);
        }
    }
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
