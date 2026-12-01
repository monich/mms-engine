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

#define GLOG_MODULE_NAME mms_settings_log

#include "mms_engine_settings.h"
#include "mms_lib_log.h"

#include <dconf.h>

#include <gutil_log.h>
#include <gutil_misc.h>

typedef MMSSettingsClass MMSEngineSettingsClass;
typedef struct mms_engine_settings {
    MMSSettings settings;
    MMSSettingsSimDataCopy imsi_data;
    char* imsi;
    char* dir;
    DConfClient* client;
    gulong changed_signal_id;
} MMSEngineSettings;

#define PARENT_CLASS mms_engine_settings_parent_class
#define THIS_TYPE mms_engine_settings_get_type()
#define THIS(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, THIS_TYPE, MMSEngineSettings)

G_DEFINE_TYPE(MMSEngineSettings, mms_engine_settings, MMS_TYPE_SETTINGS)

#define MMS_DCONF_CHANGED_SIGNAL    "changed"
#define MMS_DCONF_PATH_PREFIX_OLD   "/"
#define MMS_DCONF_PATH_SUFFIX_OLD   "/"
#define MMS_DCONF_PATH_PREFIX       "/imsi/"
#define MMS_DCONF_PATH_SUFFIX       "/mms/"

#define mms_engine_settings_path(imsi) g_strconcat(\
    MMS_DCONF_PATH_PREFIX, imsi, MMS_DCONF_PATH_SUFFIX, NULL)
#define mms_engine_settings_path_old(imsi) g_strconcat(\
    MMS_DCONF_PATH_PREFIX_OLD, imsi, MMS_DCONF_PATH_SUFFIX_OLD, NULL)

#define MMS_DCONF_KEY_USER_AGENT    "user-agent"
#define MMS_DCONF_KEY_UAPROF        "user-agent-profile"
#define MMS_DCONF_KEY_SIZE_LIMIT    "max-message-size"
#define MMS_DCONF_KEY_MAX_PIXELS    "max-pixels"
#define MMS_DCONF_KEY_ALLOW_DR      "allow-delivery-reports"

typedef struct mms_engine_settings_key {
    const char* name;
    unsigned int override_flag;
    void (*fn_update)(MMSSettingsSimDataCopy* dest, GVariant* variant);
} MMSEngineSettingsKey;

static
gboolean
mms_engine_settings_get_uint32(
    GVariant* variant,
    unsigned int* value)
{
    if (variant) {
        GVariantClass klass = g_variant_classify(variant);
        if (klass == G_VARIANT_CLASS_UINT32) {
            /* Normal, most common use case */
            *value = g_variant_get_uint32(variant);
            return TRUE;
        } else if (klass == G_VARIANT_CLASS_INT32) {
            /* Typical result of updating dconf value from command line */
            gint32 i32 = g_variant_get_int32(variant);
            GASSERT(i32 >= 0);
            if (i32 >= 0) {
                *value = i32;
                return TRUE;
            }
            /* The rest is not so typical */
        } else if (klass == G_VARIANT_CLASS_INT16) {
            gint16 i16 = g_variant_get_int16(variant);
            GASSERT(i16 >= 0);
            if (i16 >= 0) {
                *value = i16;
                return TRUE;
            }
        } else if (klass == G_VARIANT_CLASS_INT64) {
            gint64 i64 = g_variant_get_int64(variant);
            GASSERT(i64 >= 0 && i64 <= (gint64)UINT_MAX);
            if (i64 >= 0 && i64 <= (gint64)UINT_MAX) {
                *value = (unsigned int)i64;
                return TRUE;
            }
        } else if (klass == G_VARIANT_CLASS_BYTE) {
            *value = g_variant_get_byte(variant);
            return TRUE;
        } else if (klass == G_VARIANT_CLASS_UINT16) {
            *value = g_variant_get_uint16(variant);
            return TRUE;
        } else if (klass == G_VARIANT_CLASS_UINT64) {
            guint64 u64 = g_variant_get_uint64(variant);
            if (u64 <= UINT_MAX) {
                *value = (unsigned int)u64;
                return TRUE;
            }
        } else if (klass == G_VARIANT_CLASS_DOUBLE) {
            gdouble d = g_variant_get_double(variant);
            if (d >= 0.0 && d <= (double)UINT_MAX) {
                *value = (unsigned int)d;
                return TRUE;
            }
        } else {
            GERR("Unexpected variant type \'%c\'", (char)klass);
            return FALSE;
        }
        GERR("Unable to convert variant type \'%c\'", (char)klass);
    }
    return FALSE;
}

static
void
mms_engine_settings_update_user_agent(
    MMSSettingsSimDataCopy* dest,
    GVariant* variant)
{
    const char* value = g_variant_get_string(variant, NULL);
    GDEBUG(MMS_DCONF_KEY_USER_AGENT " = %s", value);
    g_free(dest->user_agent);
    dest->data.user_agent = dest->user_agent = g_strdup(value);
}

static
void
mms_engine_settings_update_uaprof(
    MMSSettingsSimDataCopy* dest,
    GVariant* variant)
{
    const char* value = g_variant_get_string(variant, NULL);
    GDEBUG(MMS_DCONF_KEY_UAPROF " = %s", value);
    g_free(dest->uaprof);
    dest->data.uaprof = dest->uaprof = g_strdup(value);
}

static
void
mms_engine_settings_update_size_limit(
    MMSSettingsSimDataCopy* dest,
    GVariant* variant)
{
    if (mms_engine_settings_get_uint32(variant, &dest->data.size_limit)) {
        GDEBUG(MMS_DCONF_KEY_SIZE_LIMIT " = %u", dest->data.size_limit);
    } else {
        GWARN("Unable to decode " MMS_DCONF_KEY_SIZE_LIMIT " value");
    }
}

static
void
mms_engine_settings_update_max_pixels(
    MMSSettingsSimDataCopy* dest,
    GVariant* variant)
{
    if (mms_engine_settings_get_uint32(variant, &dest->data.max_pixels)) {
        GDEBUG(MMS_DCONF_KEY_MAX_PIXELS " = %u", dest->data.max_pixels);
    } else {
        GWARN("Unable to decode " MMS_DCONF_KEY_MAX_PIXELS " value");
    }
}

static
void
mms_engine_settings_update_allow_dr(
    MMSSettingsSimDataCopy* dest,
    GVariant* variant)
{
    const gboolean value = g_variant_get_boolean(variant);
    GDEBUG(MMS_DCONF_KEY_ALLOW_DR " = %s", value ? "true" : "false");
    dest->data.allow_dr = value;
}

static const MMSEngineSettingsKey mms_engine_settings_keys[] = {
    {
        MMS_DCONF_KEY_USER_AGENT,
        MMS_SETTINGS_FLAG_OVERRIDE_USER_AGENT,
        mms_engine_settings_update_user_agent
    },{
        MMS_DCONF_KEY_UAPROF,
        MMS_SETTINGS_FLAG_OVERRIDE_UAPROF,
        mms_engine_settings_update_uaprof
    }, {
        MMS_DCONF_KEY_SIZE_LIMIT,
        MMS_SETTINGS_FLAG_OVERRIDE_SIZE_LIMIT,
        mms_engine_settings_update_size_limit
    }, {
        MMS_DCONF_KEY_MAX_PIXELS,
        MMS_SETTINGS_FLAG_OVERRIDE_MAX_PIXELS,
        mms_engine_settings_update_max_pixels
    },{
        MMS_DCONF_KEY_ALLOW_DR,
        MMS_SETTINGS_FLAG_OVERRIDE_ALLOW_DR,
        mms_engine_settings_update_allow_dr
    }
};

static
const MMSEngineSettingsKey*
mms_engine_settings_key(
    const char* name)
{
    unsigned int i;
    for (i=0; i<G_N_ELEMENTS(mms_engine_settings_keys); i++) {
        if (!strcmp(name, mms_engine_settings_keys[i].name)) {
            return mms_engine_settings_keys + i;
        }
    }
    return NULL;
}

static
void
mms_engine_settings_key_changed(
    MMSEngineSettings* self,
    const char* name)
{
    const MMSEngineSettingsKey* key = mms_engine_settings_key(name);

    if (key) {
        unsigned int override = key->override_flag;
        if (override && (self->settings.flags & override) == override) {
            /* Value is fixed from the command line */
            GDEBUG("%s changed (ignored)", name);
        } else {
            /* Query and parse the value */
            char* path = g_strconcat(self->dir, name, NULL);
            GVariant* value = dconf_client_read(self->client, path);

            GASSERT(value);
            if (value) {
                key->fn_update(&self->imsi_data, value);
                g_variant_unref(value);
            }
            g_free(path);
        }
    } else {
        GDEBUG("Key %s/%s changed - ignoring", self->dir, name);
    }
}

static
void
mms_engine_settings_changed(
    DConfClient* client,
    const char* prefix,
    GStrv changes,
    const char* tag,
    MMSEngineSettings* self)
{
    GASSERT(self->client == client);
    if (self->dir) {
        if (*changes && **changes) {
            /* Multiple values have changed */
            if (!strcmp(self->dir, prefix)) {
                while (*changes) {
                    mms_engine_settings_key_changed(self, *changes);
                    changes++;
                }
                return;
            }
        } else {
            /* Single value has changed */
            const size_t dlen = strlen(self->dir);
            const size_t plen = strlen(prefix);

            if (plen > dlen && strncmp(prefix, self->dir, dlen) == 0) {
                mms_engine_settings_key_changed(self, prefix + dlen);
                return;
            }
        }
    }
    GDEBUG("Path %s has changed - ignoring", prefix);
}

static
void
mms_engine_settings_unwatch(
    MMSEngineSettings* self)
{
    if (self->dir) {
        unsigned int i;

        GDEBUG("Detaching from %s", self->dir);
        for (i = 0; i < G_N_ELEMENTS(mms_engine_settings_keys); i++) {
            const MMSEngineSettingsKey* key = mms_engine_settings_keys + i;
            char* path = g_strconcat(self->dir, key->name, NULL);

            dconf_client_unwatch_sync(self->client, path);
            g_free(path);
        }
        g_free(self->dir);
        self->dir = NULL;
    }
    if (self->imsi) {
        g_free(self->imsi);
        self->imsi = NULL;
    }
}

static
const MMSSettingsSimData*
mms_engine_settings_get_sim_data(
    MMSSettings* settings,
    const char* imsi)
{
    MMSEngineSettings* self = THIS(settings);

    if (imsi && imsi[0] && self->client) {
        if (!self->imsi || strcmp(self->imsi, imsi)) {
            char* dir = mms_engine_settings_path(imsi);
            char* dir_old = mms_engine_settings_path_old(imsi);
            gchar** names;
            gint j, n = 0;
            unsigned int i;

            mms_engine_settings_unwatch(self);
            mms_settings_sim_data_copy(&self->imsi_data,
                &settings->sim_defaults.data);

            GDEBUG("Attaching to %s", dir);

            /* Migrate settings from old to the new location. */
            names = dconf_client_list(self->client, dir_old, &n);
            for (j=0; j<n; j++) {
                const char* name = names[j];
                const MMSEngineSettingsKey* key = mms_engine_settings_key(name);
                if (key) {
                    /* Known key found - migrate it */
                    char* from = g_strconcat(dir_old, name, NULL);
                    char* to = g_strconcat(dir, name, NULL);
                    GVariant* value = dconf_client_read(self->client, from);

                    GDEBUG("Migrating %s -> %s", from, to);
                    GASSERT(value);
                    if (value) {
                        GError* error = NULL;
                        if (!dconf_client_write_sync(self->client,
                            to, value, NULL, NULL, &error) ||
                            !dconf_client_write_sync(self->client,
                            from, NULL, NULL, NULL, &error)) {
                            GERR("%s", GERRMSG(error));
                            g_error_free(error);
                        }
                        g_variant_unref(value);
                    }
                    g_free(from);
                    g_free(to);
                }
            }

            g_strfreev(names);
            g_free(dir_old);

            self->imsi = g_strdup(imsi);
            self->dir = dir;

            /* Attach to the new path and query current settings */
            for (i = 0; i < G_N_ELEMENTS(mms_engine_settings_keys); i++) {
                const MMSEngineSettingsKey* key = mms_engine_settings_keys + i;
                char* path = g_strconcat(dir, key->name, NULL);
                GVariant* value = dconf_client_read(self->client, path);

                dconf_client_watch_sync(self->client, path);
                if (value) {
                    key->fn_update(&self->imsi_data, value);
                    g_variant_unref(value);
                }
                g_free(path);
            }
        }
        return &self->imsi_data.data;
    } else {
        return &self->settings.sim_defaults.data;
    }
}

static
void
mms_engine_settings_dispose(
    GObject* object)
{
    MMSEngineSettings* self = THIS(object);

    mms_engine_settings_unwatch(self);
    if (self->changed_signal_id) {
        g_signal_handler_disconnect(self->client, self->changed_signal_id);
        self->changed_signal_id = 0;
    }
    G_OBJECT_CLASS(PARENT_CLASS)->dispose(object);
}

static
void
mms_engine_settings_finalize(
    GObject* object)
{
    MMSEngineSettings* self = THIS(object);

    gutil_object_unref(self->client);
    mms_settings_sim_data_reset(&self->imsi_data);
    G_OBJECT_CLASS(PARENT_CLASS)->finalize(object);
}

/**
 * Per class initializer
 */
static
void
mms_engine_settings_class_init(
    MMSSettingsClass* klass)
{
    klass->fn_get_sim_data = mms_engine_settings_get_sim_data;
    G_OBJECT_CLASS(klass)->dispose = mms_engine_settings_dispose;
    G_OBJECT_CLASS(klass)->finalize = mms_engine_settings_finalize;
}

/**
 * Per instance initializer
 */
static
void
mms_engine_settings_init(
    MMSEngineSettings* self)
{
    self->client = dconf_client_new();
    if (self->client) {
        self->changed_signal_id = g_signal_connect(self->client,
            MMS_DCONF_CHANGED_SIGNAL, G_CALLBACK(mms_engine_settings_changed),
            self);
    }
}

/**
 * Instantiates Dconf settings implementation.
 */
MMSSettings*
mms_engine_settings_new(
    const MMSConfig* config,
    const MMSSettingsSimData* defaults)
{
    MMSSettings* settings = g_object_new(THIS_TYPE, NULL);

    mms_settings_sim_data_copy(&settings->sim_defaults, defaults);
    settings->config = config;
    return settings;
}

/*
 * Local Variables:
 * mode: C
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
