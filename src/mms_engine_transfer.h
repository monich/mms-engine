/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2016-2019 Jolla Ltd.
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

#ifndef MMS_ENGINE_TRANSFER_H
#define MMS_ENGINE_TRANSFER_H

#include <dbusaccess_types.h>

#include <gio/gio.h>

typedef struct mms_transfer_key {
    const char* id;
    const char* type;
} MMSTransferKey;

typedef struct mms_engine_transfer_list MMSEngineTransferList;
typedef struct mms_engine_transfer_priv MMSEngineTransferPriv;
typedef struct mms_engine_transfer {
    GObject object;
    MMSEngineTransferPriv* priv;
    MMSEngineTransferList* list;
    MMSTransferKey key;
    const char* path;
} MMSEngineTransfer;

GType mms_engine_transfer_get_type(void);
#define MMS_TYPE_ENGINE_TRANSFER (mms_engine_transfer_get_type())
#define MMS_ENGINE_TRANSFER(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, \
    MMS_TYPE_ENGINE_TRANSFER, MMSEngineTransfer)

MMSEngineTransfer*
mms_engine_transfer_new(
    GDBusConnection* bus,
    DA_BUS da_bus,
    DAPolicy* access,
    const char* id,
    const char* type);

void
mms_engine_transfer_send_progress(
    MMSEngineTransfer* transfer,      /* Instance */
    guint sent,                     /* Bytes sent so far */
    guint total);                   /* Total bytes to send */

void
mms_engine_transfer_receive_progress(
    MMSEngineTransfer* transfer,      /* Instance */
    guint received,                 /* Bytes received so far */
    guint total);                   /* Total bytes to receive*/

void
mms_engine_transfer_finished(
    MMSEngineTransfer* transfer);

#endif /* MMS_ENGINE_TRANSFER_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */

