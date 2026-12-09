/* This library is free software; you can redistribute it and/or modify it
   under the terms of the GNU Lesser General Public License as published by the
   Free Software Foundation; either version 2.1 of the License, or (at your
   option) any later version.

   This library is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
   FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for more
   details.

   You should have received a copy of the GNU Lesser General Public License along
   with this library; if not, write to the Free Software Foundation, Inc., 51
   Franklin St, Fifth Floor, Boston, MA 02110, USA */

#include <string.h>
#include "uca-net-protocol.h"

gchar *
uca_net_read_property_text (GInputStream *input, UcaNetMessageType type, gboolean legacy_native, GError **error)
{
    gsize size;
    guint32 reply_type;

    if (type == UCA_NET_MESSAGE_GET_PROPERTY_LONG) {
        UcaNetMessageLongPropertyReply reply;

        if (!uca_net_read_exact (input, &reply, sizeof (reply), error))
            return NULL;
        reply_type = reply.type;
        size = GUINT32_FROM_BE (reply.size_be);
    }
    else if (legacy_native) {
        UcaNetMessageNativePropertyReply reply;

        if (!uca_net_read_exact (input, &reply, sizeof (reply), error))
            return NULL;
        reply_type = reply.type;
        size = reply.size;
    }
    else {
        UcaNetMessageGetPropertyReply reply;

        if (!uca_net_read_exact (input, &reply, sizeof (reply), error))
            return NULL;
        if (reply.type == type)
            return g_strndup (reply.property_value, sizeof (reply.property_value));
        reply_type = reply.type;
        size = 0;
    }

    if (reply_type != type || size == 0 || size > UCA_NET_MAX_PROPERTY_BYTES) {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                     "Invalid property reply: type %u, size %" G_GSIZE_FORMAT, reply_type, size);
        return NULL;
    }

    gchar *text = g_try_malloc (size);
    if (text == NULL) {
        g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_NO_SPACE, "Cannot allocate property value");
        return NULL;
    }
    if (!uca_net_read_exact (input, text, size, error)) {
        g_free (text);
        return NULL;
    }
    if (memchr (text, '\0', size) != text + size - 1) {
        g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "Invalid property string terminator");
        g_free (text);
        return NULL;
    }
    return text;
}

gboolean
uca_net_write_property_text (GOutputStream *output, UcaNetMessageType type, gboolean legacy_native,
                             const gchar *text, GError **error)
{
    if (text == NULL)
        text = "";

    if (type == UCA_NET_MESSAGE_GET_PROPERTY && !legacy_native) {
        UcaNetMessageGetPropertyReply reply = { .type = type };

        g_strlcpy (reply.property_value, text, sizeof (reply.property_value));
        return g_output_stream_write_all (output, &reply, sizeof (reply), NULL, NULL, error);
    }

    gsize length = strlen (text);
    if (length >= UCA_NET_MAX_PROPERTY_BYTES) {
        g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "Property value exceeds protocol limit");
        return FALSE;
    }

    if (type == UCA_NET_MESSAGE_GET_PROPERTY_LONG) {
        UcaNetMessageLongPropertyReply reply = { type, GUINT32_TO_BE ((guint32) length + 1) };

        if (!g_output_stream_write_all (output, &reply, sizeof (reply), NULL, NULL, error))
            return FALSE;
    }
    else {
        UcaNetMessageNativePropertyReply reply = { .type = type, .size = length + 1 };

        if (!g_output_stream_write_all (output, &reply, sizeof (reply), NULL, NULL, error))
            return FALSE;
    }
    return g_output_stream_write_all (output, text, length + 1, NULL, NULL, error);
}
