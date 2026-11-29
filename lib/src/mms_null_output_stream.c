/*
 * Copyright (C) 2026 Jolla Mobile Ltd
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

#include "mms_null_output_stream.h"

typedef GOutputStream MMSNullOutputStream;
typedef GOutputStreamClass MMSNullOutputStreamClass;

G_DEFINE_TYPE(MMSNullOutputStream, mms_null_output_stream, G_TYPE_OUTPUT_STREAM)

GOutputStream*
mms_null_output_stream_new()
{
    return g_object_new(mms_null_output_stream_get_type(), NULL);
}

static
gssize
mms_null_output_stream_write(
    GOutputStream* stream,
    const void* buffer,
    gsize count,
    GCancellable* cancellable,
    GError** error)
{
    return (gssize) count;
}

static
void
mms_null_output_stream_init(
    MMSNullOutputStream* self)
{
}

static
void
mms_null_output_stream_class_init(
    MMSNullOutputStreamClass* klass)
{
    klass->write_fn = mms_null_output_stream_write;
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
