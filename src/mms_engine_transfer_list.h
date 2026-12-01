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

#ifndef MMS_ENGINE_TRANSFER_LIST_H
#define MMS_ENGINE_TRANSFER_LIST_H

#include "mms_transfer_list.h"

#include <dbusaccess_types.h>

/* m(METHOD_NAME,method_name,signal-name) */
#define MMS_ENGINE_TRANSFER_LIST_METHODS(m) \
    m(GET,get,"get")

typedef enum mms_transfer_list_action {
    /* Action ids must be non-zero, shift those by one */
    MMS_TRANSFER_LIST_ACTION_NONE = 0,
    #define MMS_TRANSFER_LIST_ACTION_(ID,id,sig) MMS_TRANSFER_LIST_ACTION_##ID,
    MMS_ENGINE_TRANSFER_LIST_METHODS(MMS_TRANSFER_LIST_ACTION_)
    #undef MMS_TRANSFER_LIST_ACTION_
} MMS_TRANSFER_LIST_ACTION;

/* m(METHOD_NAME,method_name,signal-name) */
#define MMS_ENGINE_TRANSFER_METHODS(m) \
    m(GET_ALL,get_all,"get-all") \
    m(ENABLE_UPDATES,enable_updates,"enable-updates") \
    m(DISABLE_UPDATES,disable_updates,"disable-updates") \
    m(GET_INTERFACE_VERSION,get_interface_version,"get-interface-version") \
    m(GET_SEND_PROGRESS,get_send_progress,"get-send-progress") \
    m(GET_RECEIVE_PROGRESS,get_receive_progress,"get-receive-progress")

typedef enum mms_transfer_action {
    /* Action ids must be non-zero, shift those by one */
    MMS_TRANSFER_ACTION_NONE = 0,
    #define MMS_TRANSFER_ACTION_(ID,id,sig) MMS_TRANSFER_ACTION_##ID,
    MMS_ENGINE_TRANSFER_METHODS(MMS_TRANSFER_ACTION_)
    #undef MMS_TRANSFER_ACTION_
} MMS_TRANSFER_ACTION;

MMSTransferList*
mms_engine_transfer_list_new(
    DAPolicy* tx_list_access,
    DAPolicy* tx_access);

#endif /* MMS_ENGINE_TRANSFER_LIST_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */

