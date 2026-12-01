/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2013-2016 Jolla Ltd.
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

#ifndef MMS_ENGINE_CONNECTION_H
#define MMS_ENGINE_CONNECTION_H

#include "mms_connection.h"

MMSConnection*
mms_engine_connection_new(
    MMSConnMan* cm,
    const char* imsi,
    MMS_CONNECTION_TYPE type);

#endif /* MMS_ENGINE_CONNECTION_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
