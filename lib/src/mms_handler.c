/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2013-2017 Jolla Ltd.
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

#define GLOG_MODULE_NAME mms_handler_log

#include "mms_handler.h"

#include <gutil_log.h>

GLOG_MODULE_DEFINE("mms-handler");

#define PARENT_CLASS mms_handler_parent_class
#define THIS_TYPE MMS_TYPE_HANDLER
#define THIS(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, THIS_TYPE, MMSHandler)
#define GET_THIS_CLASS(obj) \
    (G_TYPE_INSTANCE_GET_CLASS((obj), THIS_TYPE, MMSHandlerClass))

G_DEFINE_ABSTRACT_TYPE(MMSHandler, mms_handler, G_TYPE_OBJECT)

enum {
    MMS_HANDLER_SIGNAL_DONE,
    MMS_HANDLER_SIGNAL_COUNT
};

#define MMS_HANDLER_SIGNAL_DONE_NAME "mms-handler-done"

static guint mms_handler_signals[MMS_HANDLER_SIGNAL_COUNT] = { 0 };

static
void
mms_handler_finalize(
    GObject* object)
{
    GVERBOSE_("%p", object);
    GASSERT(!THIS(object)->busy);
    G_OBJECT_CLASS(PARENT_CLASS)->finalize(object);
}

static
void
mms_handler_class_init(
    MMSHandlerClass* klass)
{
    mms_handler_signals[MMS_HANDLER_SIGNAL_DONE] =
        g_signal_new(MMS_HANDLER_SIGNAL_DONE_NAME,
            G_OBJECT_CLASS_TYPE(klass), G_SIGNAL_RUN_FIRST,
            0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    G_OBJECT_CLASS(klass)->finalize = mms_handler_finalize;
}

static
void
mms_handler_init(
    MMSHandler* self)
{
    GVERBOSE_("%p", self);
}

MMSHandler*
mms_handler_ref(
    MMSHandler* self)
{
    if (G_LIKELY(self)) {
        GASSERT(THIS(self));
        g_object_ref(self);
    }
    return self;
}

void
mms_handler_unref(
    MMSHandler* self)
{
    if (G_LIKELY(self)) {
        GASSERT(THIS(self));
        g_object_unref(self);
    }
}

gulong
mms_handler_add_done_callback(
    MMSHandler* self,
    mms_handler_event_fn fn,
    void* param)
{
    if (G_LIKELY(self) && G_LIKELY(fn)) {
        return g_signal_connect_data(self, MMS_HANDLER_SIGNAL_DONE_NAME,
            G_CALLBACK(fn), param, NULL, 0);
    }
    return 0;
}

void
mms_handler_remove_callback(
    MMSHandler* self,
    gulong handler_id)
{
    if (G_LIKELY(self) && G_LIKELY(handler_id)) {
        g_signal_handler_disconnect(self, handler_id);
    }
}

MMSHandlerMessageNotifyCall*
mms_handler_message_notify(
    MMSHandler* self,
    const char* imsi,
    const char* from,
    const char* subject,
    time_t expiry,
    GBytes* push,
    const char* location,
    mms_handler_message_notify_complete_fn cb,
    void* param)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_notify) {
            if (!from) from = "";
            if (!subject) subject = "";
            return klass->fn_message_notify(self, imsi, from, subject, expiry,
                push, location, cb, param);
        }
    }
    return NULL;
}

void
mms_handler_message_notify_cancel(
    MMSHandler* self,
    MMSHandlerMessageNotifyCall* call)
{
    if (G_LIKELY(self) && G_LIKELY(call)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_notify_cancel) {
            klass->fn_message_notify_cancel(self, call);
        }
    }
}

MMSHandlerMessageReceivedCall*
mms_handler_message_received(
    MMSHandler* self,
    MMSMessage* msg,
    mms_handler_message_received_complete_fn cb,
    void* param)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_received) {
            return klass->fn_message_received(self, msg, cb, param);
        }
    }
    return NULL;
}

void
mms_handler_message_received_cancel(
    MMSHandler* self,
    MMSHandlerMessageReceivedCall* call)
{
    if (G_LIKELY(self) && G_LIKELY(call)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_received_cancel) {
            klass->fn_message_received_cancel(self, call);
        }
    }
}

gboolean
mms_handler_message_receive_state_changed(
    MMSHandler* self,
    const char* id,
    MMS_RECEIVE_STATE state)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_receive_state_changed) {
            return klass->fn_message_receive_state_changed(self, id, state);
        }
    }
    return FALSE;
}

gboolean
mms_handler_message_send_state_changed(
    MMSHandler* self,
    const char* id,
    MMS_SEND_STATE state,
    const char* details)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_send_state_changed) {
            return klass->fn_message_send_state_changed(self, id, state,
                details);
        }
    }
    return FALSE;
}

gboolean
mms_handler_message_sent(
    MMSHandler* self,
    const char* id,
    const char* msgid)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_message_sent) {
            return klass->fn_message_sent(self, id, msgid);
        }
    }
    return FALSE;
}

gboolean
mms_handler_delivery_report(
    MMSHandler* self,
    const char* imsi,
    const char* msgid,
    const char* recipient,
    MMS_DELIVERY_STATUS ds)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_delivery_report) {
            return klass->fn_delivery_report(self, imsi, msgid, recipient, ds);
        }
    }
    return FALSE;
}

gboolean
mms_handler_read_report(
    MMSHandler* self,
    const char* imsi,
    const char* msgid,
    const char* recipient,
    MMS_READ_STATUS rs)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_read_report) {
            return klass->fn_read_report(self, imsi, msgid, recipient, rs);
        }
    }
    return FALSE;
}

gboolean
mms_handler_read_report_send_status(
    MMSHandler* self,
    const char* id,
    MMS_READ_REPORT_STATUS status)
{
    if (G_LIKELY(self)) {
        MMSHandlerClass* klass = GET_THIS_CLASS(self);

        if (klass->fn_read_report_send_status) {
            return klass->fn_read_report_send_status(self, id, status);
        }
    }
    return FALSE;
}

void
mms_handler_busy_update(
    MMSHandler* self,
    int change)
{
    GASSERT(change);
    if (G_LIKELY(self) && G_LIKELY(change)) {
        self->busy += change;
        GASSERT(self->busy >= 0);
        if (self->busy < 1) {
            g_signal_emit(self, mms_handler_signals[MMS_HANDLER_SIGNAL_DONE], 0);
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
