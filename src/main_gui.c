#include "qm_core.h"

#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

static gchar *find_resource(const char *rel_path) {
    gchar *exe_dir = NULL;

#ifdef _WIN32
    char exe_buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe_buf, (DWORD)sizeof(exe_buf));
    if (len > 0 && len < sizeof(exe_buf)) {
        exe_dir = g_path_get_dirname(exe_buf);
    }
#else
    gchar *exe_path = g_file_read_link("/proc/self/exe", NULL);
    if (exe_path != NULL) {
        exe_dir = g_path_get_dirname(exe_path);
        g_free(exe_path);
    }
#endif

    if (exe_dir != NULL) {
        gchar *direct = g_build_filename(exe_dir, rel_path, NULL);
        if (g_file_test(direct, G_FILE_TEST_EXISTS)) {
            g_free(exe_dir);
            return direct;
        }
        g_free(direct);

        gchar *parent = g_build_filename(exe_dir, "..", rel_path, NULL);
        g_free(exe_dir);
        if (g_file_test(parent, G_FILE_TEST_EXISTS)) {
            return parent;
        }
        g_free(parent);
    }

    return g_strdup(rel_path);
}

static void show_possible_functions(GtkButton *button, gpointer user_data) {
    (void)button;
    GtkBuilder *builder = GTK_BUILDER(user_data);

    GtkEntry *minterms_entry = GTK_ENTRY(gtk_builder_get_object(builder, "minterms_entry"));
    GtkEntry *dontcares_entry = GTK_ENTRY(gtk_builder_get_object(builder, "dontcares_entry"));
    GtkSpinButton *vars_spin = GTK_SPIN_BUTTON(gtk_builder_get_object(builder, "vars_num_spinbutton"));
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(gtk_builder_get_object(builder, "textbuffer1"));

    int vars = gtk_spin_button_get_value_as_int(vars_spin);
    const char *minterms_text = gtk_entry_get_text(minterms_entry);

    QmU64List minterms = {NULL, 0};
    QmU64List dontcares = {NULL, 0};
    QmStringList solutions = {NULL, 0};
    GString *out = g_string_new(NULL);

    QmStatus st = qm_parse_u64_list(minterms_text, vars, &minterms);
    if (st != QM_OK) {
        g_string_printf(out, "ERROR: %s", qm_status_message(st));
        goto display;
    }

    if (gtk_widget_get_visible(GTK_WIDGET(dontcares_entry))) {
        const char *dc_text = gtk_entry_get_text(dontcares_entry);
        const char *p = dc_text;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            p++;
        }
        if (*p != '\0') {
            st = qm_parse_u64_list(dc_text, vars, &dontcares);
            if (st != QM_OK) {
                g_string_printf(out, "ERROR (Don't-Cares): %s", qm_status_message(st));
                goto display;
            }
        }
    }

    st = qm_solve(vars,
                  minterms.items, minterms.count,
                  dontcares.items, dontcares.count,
                  &solutions);
    if (st != QM_OK) {
        g_string_printf(out, "ERROR: %s", qm_status_message(st));
        goto display;
    }

    for (size_t i = 0; i < solutions.count; i++) {
        g_string_append_printf(out, "F%" G_GSIZE_FORMAT " = %s\n", i, solutions.items[i]);
    }

display:
    gtk_text_buffer_set_text(buffer, out->str, (gint)out->len);
    g_string_free(out, TRUE);
    qm_string_list_free(&solutions);
    qm_u64_list_free(&dontcares);
    qm_u64_list_free(&minterms);
}

static void on_toggle(GtkToggleButton *tglbtn, gpointer user_data) {
    GtkBuilder *builder = GTK_BUILDER(user_data);
    gboolean active = gtk_toggle_button_get_active(tglbtn);
    GtkWidget *dc_entry = GTK_WIDGET(gtk_builder_get_object(builder, "dontcares_entry"));
    GtkWidget *dc_label = GTK_WIDGET(gtk_builder_get_object(builder, "dontcares_label"));
    gtk_widget_set_visible(dc_entry, active);
    gtk_widget_set_visible(dc_label, active);
}

static void on_activate(GtkApplication *app, gpointer user_data) {
    (void)user_data;
    GError *error = NULL;
    GtkBuilder *builder = gtk_builder_new();
    gchar *ui_path = find_resource("ui/main.glade");

    if (!gtk_builder_add_from_file(builder, ui_path, &error)) {
        fprintf(stderr, "Error loading UI file '%s': %s\n", ui_path, error->message);
        GtkWidget *dialog = gtk_message_dialog_new(
            NULL,
            GTK_DIALOG_MODAL,
            GTK_MESSAGE_ERROR,
            GTK_BUTTONS_CLOSE,
            "Failed to load interface file:\n%s\n\n%s",
            ui_path,
            error->message);
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        g_clear_error(&error);
        g_free(ui_path);
        g_object_unref(builder);
        g_application_quit(G_APPLICATION(app));
        return;
    }
    g_free(ui_path);

    GtkWidget *window = GTK_WIDGET(gtk_builder_get_object(builder, "window"));
    gchar *icon_path = find_resource("assets/app.ico");
    if (g_file_test(icon_path, G_FILE_TEST_EXISTS)) {
        gtk_window_set_icon_from_file(GTK_WINDOW(window), icon_path, NULL);
    }
    g_free(icon_path);

    gtk_application_add_window(app, GTK_WINDOW(window));
    g_object_set_data_full(G_OBJECT(window), "builder", g_object_ref(builder), g_object_unref);

    GtkButton *calc_btn = GTK_BUTTON(gtk_builder_get_object(builder, "calculation_button"));
    g_signal_connect(calc_btn, "clicked", G_CALLBACK(show_possible_functions), builder);

    GtkToggleButton *toggle_btn = GTK_TOGGLE_BUTTON(gtk_builder_get_object(builder, "togglebutton"));
    g_signal_connect(toggle_btn, "toggled", G_CALLBACK(on_toggle), builder);

    gtk_widget_show_all(window);
    on_toggle(toggle_btn, builder);
    g_object_unref(builder);
}

int main(int argc, char *argv[]) {
#if GLIB_CHECK_VERSION(2, 74, 0)
    GtkApplication *app = gtk_application_new("io.github.tofyfathy12.QuineMcClusky", G_APPLICATION_DEFAULT_FLAGS);
#else
    GtkApplication *app = gtk_application_new("io.github.tofyfathy12.QuineMcClusky", G_APPLICATION_FLAGS_NONE);
#endif
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
