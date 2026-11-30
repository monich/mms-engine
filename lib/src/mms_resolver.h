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

#ifndef MMS_RESOLVER_H
#define MMS_RESOLVER_H

#include <gio/gio.h>

typedef
void
(*MMSResolverCallback)(
    GInetAddress* addr,
    gpointer user_data);

guint
mms_resolver_resolve(
    const char* name,
    const char* const* dnses,
    MMSResolverCallback cb,
    gpointer user_data);

void
mms_resolver_init(
    void);

#endif /* MMS_RESOLVER_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
