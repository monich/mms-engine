/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * Copyright (C) 2014-2016 Jolla Ltd.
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

#ifndef MMS_ENGINE_SETTINGS_H
#define MMS_ENGINE_SETTINGS_H

#include "mms_settings.h"

MMSSettings*
mms_engine_settings_new(
    const MMSConfig* config,
    const MMSSettingsSimData* defaults);

#endif /* MMS_ENGINE_SETTINGS_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
