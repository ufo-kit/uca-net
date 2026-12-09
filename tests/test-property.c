#include <string.h>
#include "uca-net-protocol.h"

static void
check_round_trip (const gchar *value, UcaNetMessageType type, gboolean native)
{
    GOutputStream *output = g_memory_output_stream_new_resizable ();
    GError *error = NULL;
    g_assert_true (uca_net_write_property_text (output, type, native, value, &error));
    g_assert_no_error (error);

    GMemoryOutputStream *memory = G_MEMORY_OUTPUT_STREAM (output);
    gconstpointer data = g_memory_output_stream_get_data (memory);
    gsize size = g_memory_output_stream_get_data_size (memory);
    GInputStream *input = g_memory_input_stream_new_from_data (data, size, NULL);
    gchar *result = uca_net_read_property_text (input, type, native, &error);
    g_assert_no_error (error);
    const gchar *expected = value != NULL ? value : "";
    if (type == UCA_NET_MESSAGE_GET_PROPERTY && !native) {
        g_assert_cmpuint (size, ==, sizeof (UcaNetMessageGetPropertyReply));
        g_assert_cmpuint (strlen (result), ==, MIN (strlen (expected), 127));
        g_assert_true (g_str_has_prefix (expected, result));
    }
    else {
        g_assert_cmpstr (result, ==, expected);
    }
    g_free (result);
    g_object_unref (input);
    g_object_unref (output);
}

static void
test_round_trips (void)
{
    const gsize lengths[] = { 0, 126, 127, 128, 129, 32768 };
    for (guint i = 0; i < G_N_ELEMENTS (lengths); i++) {
        gchar *value = g_strnfill (lengths[i], 'x');
        check_round_trip (value, UCA_NET_MESSAGE_GET_PROPERTY_LONG, FALSE);
        check_round_trip (value, UCA_NET_MESSAGE_GET_PROPERTY, FALSE);
        check_round_trip (value, UCA_NET_MESSAGE_GET_PROPERTY, TRUE);
        g_free (value);
    }
    check_round_trip (NULL, UCA_NET_MESSAGE_GET_PROPERTY_LONG, FALSE);
}

static void
test_size_limit (void)
{
    gchar *value = g_strnfill (UCA_NET_MAX_PROPERTY_BYTES, 'x');
    GOutputStream *output = g_memory_output_stream_new_resizable ();
    GError *error = NULL;
    g_assert_false (uca_net_write_property_text (output, UCA_NET_MESSAGE_GET_PROPERTY_LONG, FALSE, value, &error));
    g_assert_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA);
    g_assert_cmpuint (g_memory_output_stream_get_data_size (G_MEMORY_OUTPUT_STREAM (output)), ==, 0);
    g_clear_error (&error);
    g_object_unref (output);
    value[UCA_NET_MAX_PROPERTY_BYTES - 1] = '\0';
    check_round_trip (value, UCA_NET_MESSAGE_GET_PROPERTY_LONG, FALSE);
    g_free (value);
}

static void
test_incomplete_reads (void)
{
    const UcaNetMessageLongPropertyReply header = { UCA_NET_MESSAGE_GET_PROPERTY_LONG, GUINT32_TO_BE (4) };
    const gsize cuts[] = { 0, 1, sizeof (header) - 1, sizeof (header), sizeof (header) + 2 };
    for (guint i = 0; i < G_N_ELEMENTS (cuts); i++) {
        guint8 data[sizeof (header) + 4];
        memcpy (data, &header, sizeof (header));
        memcpy (data + sizeof (header), "abc", 4);
        GInputStream *input = g_memory_input_stream_new_from_data (data, cuts[i], NULL);
        GError *error = NULL;
        g_assert_null (uca_net_read_property_text (input, header.type, FALSE, &error));
        g_assert_error (error, G_IO_ERROR, G_IO_ERROR_PARTIAL_INPUT);
        g_clear_error (&error);
        g_object_unref (input);
    }
}

static void
test_invalid_replies (void)
{
    const UcaNetMessageLongPropertyReply headers[] = {
        { UCA_NET_MESSAGE_GET_PROPERTY, GUINT32_TO_BE (1) },
        { UCA_NET_MESSAGE_GET_PROPERTY_LONG, 0 },
        { UCA_NET_MESSAGE_GET_PROPERTY_LONG, GUINT32_TO_BE (UCA_NET_MAX_PROPERTY_BYTES + 1) },
        { UCA_NET_MESSAGE_GET_PROPERTY_LONG, GUINT32_TO_BE (1) },
    };
    for (guint i = 0; i < G_N_ELEMENTS (headers); i++) {
        GInputStream *input = g_memory_input_stream_new_from_data (&headers[i], sizeof (headers[i]), NULL);
        g_memory_input_stream_add_data (G_MEMORY_INPUT_STREAM (input), "x", 1, NULL);
        GError *error = NULL;
        g_assert_null (uca_net_read_property_text (input, UCA_NET_MESSAGE_GET_PROPERTY_LONG, FALSE, &error));
        g_assert_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA);
        g_clear_error (&error);
        g_object_unref (input);
    }
}

static void
test_write_errors (void)
{
    guint8 data[sizeof (UcaNetMessageLongPropertyReply) + 1];
    const gsize capacities[] = { 1, sizeof (data) };
    for (guint i = 0; i < G_N_ELEMENTS (capacities); i++) {
        GOutputStream *output = g_memory_output_stream_new (data, capacities[i], NULL, NULL);
        GError *error = NULL;
        g_assert_false (uca_net_write_property_text (output, UCA_NET_MESSAGE_GET_PROPERTY_LONG,
                                                    FALSE, "test", &error));
        g_assert_error (error, G_IO_ERROR, G_IO_ERROR_NO_SPACE);
        g_clear_error (&error);
        g_object_unref (output);
    }
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/property/round-trips", test_round_trips);
    g_test_add_func ("/property/size-limit", test_size_limit);
    g_test_add_func ("/property/incomplete-reads", test_incomplete_reads);
    g_test_add_func ("/property/invalid-replies", test_invalid_replies);
    g_test_add_func ("/property/write-errors", test_write_errors);
    return g_test_run ();
}
