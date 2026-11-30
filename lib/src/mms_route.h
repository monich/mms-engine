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

#ifndef MMS_ROUTE_H
#define MMS_ROUTE_H

#include <gio/gio.h>
#include <netinet/in.h>

typedef struct mms_route MMSRoute;

MMSRoute*
mms_route_new(
    const char* netif,
    GInetAddress* addr);

MMSRoute*
mms_route_new2(
    const char* netif,
    const char* addr);

MMSRoute*
mms_route_ref(
    MMSRoute* route);

void
mms_route_unref(
    MMSRoute* route);

MMSRoute**
mms_routes_new(
    const char* netif,
    const char* const* addrs);

void
mms_routes_free(
    MMSRoute** routes);

#endif /* MMS_ROUTE_H */

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
