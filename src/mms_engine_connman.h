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

#ifndef MMS_ENGINE_CONNMAN_H
#define MMS_ENGINE_CONNMAN_H

#include "mms_connman.h"

MMSConnMan*
mms_engine_connman_new(void);

#define MMS_CONNMAN_LOG_MODULES(log) \
    log(gofonoext_log) \
    log(gofono_log)

MMS_CONNMAN_LOG_MODULES(GLOG_MODULE_DECL)

#endif /* MMS_ENGINE_CONNMAN_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
