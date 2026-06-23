/* guardian-break — the break overlay.
 *
 * A short-lived GTK4 process: it shows a dimmed full-screen window with a
 * single message, a progress ring with a countdown, and a Skip button, then
 * exits. Launched by the systemd timer once per work interval; frees all
 * memory the moment it closes.
 */
#include "config.h"

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#define RING_SIZE 260       /* px, the progress ring box */
#define RING_STROKE 9.0     /* px, ring thickness */
#define FADE_MS 220.0       /* content fade-in duration */

typedef struct {
    int total;              /* break length in seconds */
    int remaining;          /* seconds left */
    GtkWidget *countdown;   /* the big number, centered in the ring */
    GtkWidget *ring;        /* GtkDrawingArea for the progress ring */
    GtkWindow *window;
    gint64 fade_start;      /* frame time when the fade began (0 = not yet) */
} BreakState;

static const char *STYLE =
    "window {"
    "  background-color: rgba(17, 19, 24, 0.96);"
    "}"
    ".guardian-message {"
    "  color: rgba(255, 255, 255, 0.62);"
    "  font-size: 22px;"
    "  font-weight: 500;"
    "  letter-spacing: 2px;"
    "}"
    ".guardian-count {"
    "  color: #ffffff;"
    "  font-size: 86px;"
    "  font-weight: 700;"
    "  font-feature-settings: \"tnum\";" /* tabular figures: no width jitter */
    "}"
    ".guardian-skip {"
    "  color: #ffffff;"
    "  background-image: none;"      /* kill the theme's light gradient */
    "  background-color: rgba(255, 255, 255, 0.10);"
    "  border: 1.5px solid rgba(255, 255, 255, 0.70);"
    "  border-radius: 999px;"
    "  padding: 12px 46px;"
    "  font-size: 16px;"
    "  font-weight: 600;"
    "  box-shadow: none;"
    "  text-shadow: none;"
    "}"
    ".guardian-skip:hover {"
    "  background-image: none;"
    "  background-color: rgba(255, 255, 255, 0.22);"
    "  border-color: #ffffff;"
    "}"
    ".guardian-skip:active {"
    "  background-image: none;"
    "  background-color: rgba(255, 255, 255, 0.30);"
    "}";

/* Accent colour of the progress arc (a calm blue). */
#define ACCENT_R 0.36
#define ACCENT_G 0.74
#define ACCENT_B 0.98

static void draw_ring(GtkDrawingArea *area, cairo_t *cr, int width, int height,
                      gpointer data)
{
    (void) area;
    BreakState *st = data;

    double cx = width / 2.0;
    double cy = height / 2.0;
    double radius = MIN(width, height) / 2.0 - RING_STROKE;
    double frac = st->total > 0 ? (double) st->remaining / st->total : 0.0;

    cairo_set_line_width(cr, RING_STROKE);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    /* Full track. */
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    cairo_arc(cr, cx, cy, radius, 0.0, 2.0 * G_PI);
    cairo_stroke(cr);

    /* Remaining time, drained clockwise from the top. */
    if (frac > 0.0) {
        double start = -G_PI / 2.0;
        cairo_set_source_rgba(cr, ACCENT_R, ACCENT_G, ACCENT_B, 1.0);
        cairo_arc(cr, cx, cy, radius, start, start + frac * 2.0 * G_PI);
        cairo_stroke(cr);
    }
}

static void refresh(BreakState *st)
{
    char *text = g_strdup_printf("%d", st->remaining);
    gtk_label_set_text(GTK_LABEL(st->countdown), text);
    g_free(text);
    gtk_widget_queue_draw(st->ring);
}

static void end_break(BreakState *st)
{
    gtk_window_close(st->window);
}

static gboolean close_now(gpointer data)
{
    end_break(data);
    return G_SOURCE_REMOVE;
}

static gboolean on_tick(gpointer data)
{
    BreakState *st = data;
    st->remaining--;
    refresh(st); /* show every value, including the final 0 */
    if (st->remaining <= 0) {
        /* Let "0" (empty ring) linger briefly before closing. */
        g_timeout_add(500, close_now, st);
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

static void on_skip(GtkButton *button, gpointer data)
{
    (void) button;
    end_break(data);
}

static gboolean on_key(GtkEventControllerKey *controller, guint keyval,
                       guint keycode, GdkModifierType state, gpointer data)
{
    (void) controller;
    (void) keycode;
    (void) state;
    if (keyval == GDK_KEY_Escape) {
        end_break(data);
        return TRUE;
    }
    return FALSE;
}

/* Ease the content from transparent to opaque over FADE_MS. */
static gboolean fade_in(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
    BreakState *st = data;
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    if (st->fade_start == 0)
        st->fade_start = now;

    double t = (now - st->fade_start) / (FADE_MS * 1000.0);
    if (t >= 1.0) {
        gtk_widget_set_opacity(widget, 1.0);
        return G_SOURCE_REMOVE;
    }
    gtk_widget_set_opacity(widget, t * (2.0 - t)); /* ease-out */
    return G_SOURCE_CONTINUE;
}

static void apply_style(void)
{
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, STYLE);
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

static void on_activate(GtkApplication *app, gpointer data)
{
    BreakState *st = data;
    apply_style();

    GtkWidget *window = gtk_application_window_new(app);
    st->window = GTK_WINDOW(window);
    gtk_window_set_decorated(st->window, FALSE);
    gtk_window_fullscreen(st->window);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 36);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_opacity(box, 0.0); /* faded in after present */

    GtkWidget *message = gtk_label_new("TIME FOR A BREAK");
    gtk_widget_add_css_class(message, "guardian-message");

    /* Progress ring with the countdown number centered on top. */
    st->ring = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->ring, RING_SIZE, RING_SIZE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->ring), draw_ring, st,
                                   NULL);

    st->countdown = gtk_label_new(NULL);
    gtk_widget_add_css_class(st->countdown, "guardian-count");
    gtk_widget_set_halign(st->countdown, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(st->countdown, GTK_ALIGN_CENTER);

    GtkWidget *ring_overlay = gtk_overlay_new();
    gtk_overlay_set_child(GTK_OVERLAY(ring_overlay), st->ring);
    gtk_overlay_add_overlay(GTK_OVERLAY(ring_overlay), st->countdown);
    gtk_widget_set_halign(ring_overlay, GTK_ALIGN_CENTER);

    GtkWidget *skip = gtk_button_new_with_label("Skip");
    gtk_widget_add_css_class(skip, "guardian-skip");
    gtk_widget_set_halign(skip, GTK_ALIGN_CENTER);
    g_signal_connect(skip, "clicked", G_CALLBACK(on_skip), st);

    gtk_box_append(GTK_BOX(box), message);
    gtk_box_append(GTK_BOX(box), ring_overlay);
    gtk_box_append(GTK_BOX(box), skip);
    gtk_window_set_child(st->window, box);

    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), st);
    gtk_widget_add_controller(window, keys);

    refresh(st);
    gtk_window_present(st->window);
    gtk_widget_add_tick_callback(box, fade_in, st, NULL);
    g_timeout_add_seconds(1, on_tick, st);
}

/* Is a process with this exact name currently running? */
static gboolean process_running(const char *name)
{
    if (name == NULL || name[0] == '\0')
        return FALSE;
    char *argv[] = {"pgrep", "-x", (char *) name, NULL};
    gint status = 0;
    gboolean spawned = g_spawn_sync(
        NULL, argv, NULL,
        G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL |
            G_SPAWN_STDERR_TO_DEV_NULL,
        NULL, NULL, NULL, NULL, &status, NULL);
    return spawned && g_spawn_check_wait_status(status, NULL);
}

/* Show the break only if a configured coding app is running. An empty
 * allowlist (or preview mode) means: always show. */
static gboolean break_allowed(void)
{
    if (g_getenv("GUARDIAN_PREVIEW") != NULL)
        return TRUE;

    gchar **apps = guardian_apps_load();
    gboolean any = FALSE;
    gboolean running = FALSE;
    for (gchar **a = apps; a != NULL && *a != NULL; a++) {
        if ((*a)[0] == '\0')
            continue;
        any = TRUE;
        if (process_running(*a)) {
            running = TRUE;
            break;
        }
    }
    g_strfreev(apps);
    return !any || running;
}

int main(int argc, char **argv)
{
    if (!break_allowed()) {
        g_message("guardian-break: no configured coding app running; skipping.");
        return 0;
    }

    GuardianConfig cfg = guardian_config_load();
    BreakState st = {
        .total = cfg.break_seconds,
        .remaining = cfg.break_seconds,
        .fade_start = 0,
    };

    GtkApplication *app =
        gtk_application_new("dev.guardian.Break", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &st);

    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
