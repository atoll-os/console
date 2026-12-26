/* kgx-window.c
 *
 * Copyright 2019-2026 Zander Brown
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "kgx-config.h"

#include <glib/gi18n.h>

#include <adwaita.h>

#ifdef HAVE_PRIEL
#include <priel.h>
#endif

#include "kgx-about.h"
#include "kgx-application.h"
#include "kgx-close-dialog.h"
#include "kgx-empty.h"
#include "kgx-file-closures.h"
#include "kgx-fullscreen-box.h"
#include "kgx-pages.h"
#include "kgx-settings.h"
#include "kgx-shared-closures.h"
#include "kgx-terminal.h"
#include "kgx-theme-switcher.h"
#include "kgx-utils.h"
#include "preferences/kgx-preferences-window.h"

#include "kgx-window.h"


/* libadwaita 1.10 looks for the name of the close button of a dialog in the
 * translations of the app */
G_GNUC_UNUSED static const char *const close_button_strings[] = {
  N_("Close"),
  N_("Close the window"),
};


typedef struct _KgxWindowPrivate KgxWindowPrivate;
struct _KgxWindowPrivate {
  KgxSettings          *settings;
  GBindingGroup        *settings_binds;

  gboolean              search_enabled;
  gboolean              floating;
  gboolean              translucent;
  gboolean              narrow;
  gboolean              handheld;
  gboolean              low;

  gboolean              close_anyway;

  /* Template widgets */
  GtkWidget            *theme_switcher;
  GtkWidget            *zoom_controls;
  GtkWidget            *menu_button;
  GtkWidget            *primary_menu_popover;
  GtkWidget            *tab_button;
  GtkWidget            *new_tab_button;
  GtkWidget            *tab_bar;
  GtkWidget            *tab_overview;
  GtkWidget            *pages;

  GBindingGroup        *surface_binds;
};


G_DEFINE_TYPE_WITH_PRIVATE (KgxWindow, kgx_window, ADW_TYPE_APPLICATION_WINDOW)


enum {
  PROP_0,
  PROP_SETTINGS,
  PROP_SEARCH_MODE_ENABLED,
  PROP_FLOATING,
  PROP_TRANSLUCENT,
  PROP_HANDHELD,
  LAST_PROP
};
static GParamSpec *pspecs[LAST_PROP] = { NULL, };


static void
kgx_window_dispose (GObject *object)
{
  KgxWindow *self = KGX_WINDOW (object);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  g_clear_object (&priv->settings);

  #ifdef HAVE_PRIEL
  if (priv->menu_button) {
    gtk_menu_button_set_create_popup_func (GTK_MENU_BUTTON (priv->menu_button), NULL, NULL, NULL);
  }
  g_clear_object (&priv->primary_menu_popover);
  #endif

  G_OBJECT_CLASS (kgx_window_parent_class)->dispose (object);
}


static void
kgx_window_set_property (GObject      *object,
                         guint         property_id,
                         const GValue *value,
                         GParamSpec   *pspec)
{
  KgxWindow *self = KGX_WINDOW (object);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  switch (property_id) {
    case PROP_SETTINGS:
      if (g_set_object (&priv->settings, g_value_get_object (value))) {
        g_object_notify_by_pspec (object, pspec);
      }
      break;
    case PROP_SEARCH_MODE_ENABLED:
      kgx_set_boolean_prop (object, pspec, &priv->search_enabled, value);
      break;
    case PROP_FLOATING:
      kgx_set_boolean_prop (object, pspec, &priv->floating, value);
      break;
    case PROP_TRANSLUCENT:
      if (kgx_set_boolean_prop (object, pspec, &priv->translucent, value)) {
        if (priv->translucent) {
          gtk_widget_add_css_class (GTK_WIDGET (self), "translucent");
        } else {
          gtk_widget_remove_css_class (GTK_WIDGET (self), "translucent");
        }
      }
      break;
    KGX_INVALID_PROP (object, property_id, pspec);
  }
}


static void
kgx_window_get_property (GObject    *object,
                         guint       property_id,
                         GValue     *value,
                         GParamSpec *pspec)
{
  KgxWindow *self = KGX_WINDOW (object);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  switch (property_id) {
    case PROP_SETTINGS:
      g_value_set_object (value, priv->settings);
      break;
    case PROP_SEARCH_MODE_ENABLED:
      g_value_set_boolean (value, priv->search_enabled);
      break;
    case PROP_FLOATING:
      g_value_set_boolean (value, priv->floating);
      break;
    case PROP_TRANSLUCENT:
      g_value_set_boolean (value, priv->translucent);
      break;
    case PROP_HANDHELD:
      g_value_set_boolean (value, priv->handheld);
      break;
    KGX_INVALID_PROP (object, property_id, pspec);
  }
}


/* A window with room for a few rows only: what a keyboard on the screen leaves of
 * a phone on its side */
#define LOW_HEIGHT 200


/* A button with the number of tabs, or a bar with all of them */
static void
update_tabs (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  gboolean button = priv->narrow || priv->low;

  gtk_widget_set_visible (priv->tab_button, button);
  gtk_widget_set_visible (priv->new_tab_button, !button);
  gtk_widget_set_visible (priv->tab_bar, !button);
}


static void
measure_again (GtkWidget *widget)
{
  gtk_widget_queue_resize (widget);

  for (GtkWidget *child = gtk_widget_get_first_child (widget);
       child;
       child = gtk_widget_get_next_sibling (child)) {
    measure_again (child);
  }
}


static void
set_low (KgxWindow *self, gboolean low)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  if (priv->low == low) {
    return;
  }

  priv->low = low;

  if (low) {
    gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_LOW);
  } else {
    gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_LOW);
  }

  update_tabs (self);

  /* GTK is about to allocate the window, and would do it with the sizes from
   * before the class changed */
  measure_again (GTK_WIDGET (self));
}


/* Not an AdwBreakpoint: one that applies takes the focus from the terminal, so the
 * keyboard would close as soon as it opens */
static void
surface_height_changed (KgxWindow  *self,
                        GParamSpec *pspec,
                        GdkSurface *surface)
{
  set_low (self, gdk_surface_get_height (surface) < LOW_HEIGHT);
}


static void
kgx_window_realize (GtkWidget *widget)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (KGX_WINDOW (widget));
  GdkSurface *surface;

  GTK_WIDGET_CLASS (kgx_window_parent_class)->realize (widget);

  surface = gtk_native_get_surface (GTK_NATIVE (widget));

  g_binding_group_set_source (priv->surface_binds, surface);

  g_signal_connect_object (surface, "notify::height",
                           G_CALLBACK (surface_height_changed), widget,
                           G_CONNECT_SWAPPED);
}


static void
kgx_window_unrealize (GtkWidget *widget)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (KGX_WINDOW (widget));

  g_binding_group_set_source (priv->surface_binds, NULL);

  GTK_WIDGET_CLASS (kgx_window_parent_class)->unrealize (widget);
}


static void
got_close (GObject      *source,
           GAsyncResult *res,
           gpointer      user_data)
{
  g_autoptr (KgxCloseDialog) dialogue = KGX_CLOSE_DIALOG (source);
  g_autoptr (KgxWindow) self = user_data;
  g_autoptr (GError) error = NULL;
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  KgxCloseDialogResult result;

  result = kgx_close_dialog_run_finish (dialogue, res, &error);

  if (G_UNLIKELY (error)) {
    g_critical ("Unexpected: %s", error->message);
    return;
  }

  if (result == KGX_CLOSE_ANYWAY) {
    priv->close_anyway = TRUE;
    gtk_window_close (GTK_WINDOW (self));
  }
}


static gboolean
kgx_window_close_request (GtkWindow *window)
{
  KgxWindow *self = KGX_WINDOW (window);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  g_autoptr (GPtrArray) children = NULL;

  if (G_UNLIKELY (kgx_settings_always_stop_train (priv->settings))) {
    return FALSE; /* Aka no, I don’t want to block closing */
  }

  children = kgx_pages_get_children (KGX_PAGES (priv->pages));

  if (children->len < 1 || priv->close_anyway) {
    if (gtk_window_is_active (GTK_WINDOW (self)) &&
        !adw_application_window_get_adaptive_preview (ADW_APPLICATION_WINDOW (self))) {
      gboolean maximised = gtk_window_is_maximized (GTK_WINDOW (self));
      gboolean fullscreen = gtk_window_is_fullscreen (GTK_WINDOW (self));
      int width, height;

      gtk_window_get_default_size (GTK_WINDOW (self), &width, &height);
      kgx_settings_set_custom_size (priv->settings,
                                    width,
                                    height,
                                    maximised,
                                    fullscreen);
    }

    return FALSE; /* Aka no, I don’t want to block closing */
  }

  kgx_close_dialog_run (g_object_new (KGX_TYPE_CLOSE_DIALOG,
                                      "context", KGX_CONTEXT_WINDOW,
                                      "commands", children,
                                      NULL),
                        GTK_WIDGET (self),
                        NULL,
                        got_close,
                        g_object_ref (self));

  return TRUE; /* Block the close */
}


static void
fullscreened_changed (KgxWindow *self)
{
  gboolean fullscreen = gtk_window_is_fullscreen (GTK_WINDOW (self));
  gtk_widget_action_set_enabled (GTK_WIDGET (self), "win.fullscreen", !fullscreen);
  gtk_widget_action_set_enabled (GTK_WIDGET (self), "win.unfullscreen", fullscreen);
}


static char *
content_or_empty (G_GNUC_UNUSED GObject *object, int n_pages)
{
  if (G_LIKELY (n_pages > 0)) {
    return g_strdup ("content");
  }

  return g_strdup ("empty");
}


static void
zoom (KgxPages  *pages,
      KgxZoom    dir,
      KgxWindow *self)
{
  GAction *action = NULL;
  GtkApplication *app = gtk_window_get_application (GTK_WINDOW (self));

  switch (dir) {
    case KGX_ZOOM_IN:
      action = g_action_map_lookup_action (G_ACTION_MAP (app), "zoom-in");
      break;
    case KGX_ZOOM_OUT:
      action = g_action_map_lookup_action (G_ACTION_MAP (app), "zoom-out");
      break;
    default:
      g_return_if_reached ();
  }

  g_action_activate (action, NULL);
}


static KgxPages *
create_tearoff_host (KgxPages *pages, KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  GtkApplication *application = gtk_window_get_application (GTK_WINDOW (self));
  KgxWindow *new_window;
  KgxWindowPrivate *new_priv;
  int width, height;

  gtk_window_get_default_size (GTK_WINDOW (self), &width, &height);

  new_window = g_object_new (KGX_TYPE_WINDOW,
                             "application", application,
                             "settings", priv->settings,
                             "default-width", width,
                             "default-height", height,
                             NULL);
  gtk_window_present (GTK_WINDOW (new_window));

  new_priv = kgx_window_get_instance_private (new_window);

  return KGX_PAGES (new_priv->pages);
}


static void
maybe_close_window (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  if (adw_tab_overview_get_open (ADW_TAB_OVERVIEW (priv->tab_overview))) {
    return;
  }

  gtk_window_close (GTK_WINDOW (self));
}


static void
status_changed (GObject *object, GParamSpec *pspec, gpointer data)
{
  KgxWindow *self = KGX_WINDOW (object);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  KgxStatus status;

  status = kgx_pages_current_status (KGX_PAGES (priv->pages));

  if (status & KGX_PLAYBOX) {
    gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_PLAYBOX);
  } else {
    gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_PLAYBOX);
  }

  if (status & KGX_REMOTE) {
    gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_REMOTE);
  } else {
    gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_REMOTE);
  }

  if (status & KGX_PRIVILEGED) {
    gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_ROOT);
  } else {
    gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_ROOT);
  }
}


static void
ringing_changed (GObject *object, GParamSpec *pspec, gpointer data)
{
  KgxWindow *self = KGX_WINDOW (object);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  if (kgx_pages_is_ringing (KGX_PAGES (priv->pages))) {
    gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_RINGING);
  } else {
    gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_RINGING);
  }
}


static void
extra_drag_drop (AdwTabBar        *bar,
                 AdwTabPage       *page,
                 GValue           *value,
                 KgxWindow        *self)
{
  KgxTab *tab = KGX_TAB (adw_tab_page_get_child (page));

  kgx_tab_extra_drop (tab, value);
}


static AdwTabPage *
create_tab_cb (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  gtk_widget_activate_action (GTK_WIDGET (self), "win.new-tab", NULL);

  return kgx_pages_get_selected_page (KGX_PAGES (priv->pages));
}


static void
update_handheld (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  gboolean handheld = priv->narrow && !priv->floating;

  if (priv->handheld == handheld) {
    return;
  }

  priv->handheld = handheld;

  if (handheld) {
    gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_HANDHELD);
  } else {
    gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_HANDHELD);
  }

  g_object_notify_by_pspec (G_OBJECT (self), pspecs[PROP_HANDHELD]);
}


static void
breakpoint_applied (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  priv->narrow = TRUE;
  update_handheld (self);
  update_tabs (self);

  gtk_widget_action_set_enabled (GTK_WIDGET (self),
                                 "win.show-tabs-desktop",
                                 FALSE);
}


static void
breakpoint_unapplied (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  gtk_widget_action_set_enabled (GTK_WIDGET (self),
                                 "win.show-tabs-desktop",
                                 TRUE);

  priv->narrow = FALSE;
  update_handheld (self);
  update_tabs (self);

  if (kgx_pages_count (KGX_PAGES (priv->pages)) > 0) {
    adw_tab_overview_set_open (ADW_TAB_OVERVIEW (priv->tab_overview), FALSE);
  }
}


/* The buttons of the header bars are for a finger in a narrow window, also
 * those of the tab overview and of the dialogs, which are in the window too.
 * The window has the class from the start and loses it when wide: the other way
 * round it would come after GTK measured the bars, about which GTK complains */
static void
wide_applied (KgxWindow *self)
{
  gtk_widget_remove_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_TOUCH);
}


static void
wide_unapplied (KgxWindow *self)
{
  gtk_widget_add_css_class (GTK_WIDGET (self), KGX_WINDOW_STYLE_TOUCH);
}


static void
close_tab_activated (GtkWidget  *widget,
                     const char *action_name,
                     GVariant   *parameter)
{
  KgxWindow *self = KGX_WINDOW (widget);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  kgx_pages_close_page (KGX_PAGES (priv->pages));
}


static void
detach_tab_activated (GtkWidget  *widget,
                      const char *action_name,
                      GVariant   *parameter)
{
  KgxWindow *self = KGX_WINDOW (widget);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  kgx_pages_detach_page (KGX_PAGES (priv->pages));
}


static void
new_activated (GtkWidget  *widget,
               const char *action_name,
               GVariant   *parameter)
{
  KgxWindow *self = KGX_WINDOW (widget);
  GtkApplication *application = NULL;
  g_autoptr (GFile) dir = NULL;

  application = gtk_window_get_application (GTK_WINDOW (self));
  dir = kgx_window_get_working_dir (self);

  kgx_application_add_terminal (KGX_APPLICATION (application),
                                NULL,
                                dir,
                                NULL,
                                NULL);
}


static void
new_tab_activated (GtkWidget  *widget,
                   const char *action_name,
                   GVariant   *parameter)
{
  KgxWindow *self = KGX_WINDOW (widget);
  GtkApplication *application = NULL;
  g_autoptr (GFile) dir = NULL;

  application = gtk_window_get_application (GTK_WINDOW (self));
  dir = kgx_window_get_working_dir (self);

  kgx_application_add_terminal (KGX_APPLICATION (application),
                                self,
                                dir,
                                NULL,
                                NULL);
}


static void
about_activated  (GtkWidget                *widget,
                  G_GNUC_UNUSED const char *action_name,
                  G_GNUC_UNUSED GVariant   *parameter)
{
  kgx_about_present_dialogue (widget);
}


static void
tab_switcher_activated (GtkWidget  *widget,
                        const char *action_name,
                        GVariant   *parameter)
{
  KgxWindow *self = KGX_WINDOW (widget);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  adw_tab_overview_set_open (ADW_TAB_OVERVIEW (priv->tab_overview), TRUE);
}


static void
show_preferences_window_activated (GtkWidget  *widget,
                                   const char *action_name,
                                   GVariant   *parameter)
{
  KgxWindowPrivate *priv =
    kgx_window_get_instance_private (KGX_WINDOW (widget));

  adw_dialog_present (g_object_new (KGX_TYPE_PREFERENCES_WINDOW,
                                    "settings", priv->settings,
                                    NULL),
                      widget);
}


static void
kgx_window_class_init (KgxWindowClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);
  GtkWindowClass *window_class = GTK_WINDOW_CLASS (klass);

  object_class->dispose = kgx_window_dispose;
  object_class->set_property = kgx_window_set_property;
  object_class->get_property = kgx_window_get_property;

  widget_class->realize = kgx_window_realize;
  widget_class->unrealize = kgx_window_unrealize;

  window_class->close_request = kgx_window_close_request;

  pspecs[PROP_SETTINGS] =
    g_param_spec_object ("settings", NULL, NULL,
                         KGX_TYPE_SETTINGS,
                         G_PARAM_READWRITE | G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  pspecs[PROP_SEARCH_MODE_ENABLED] =
    g_param_spec_boolean ("search-mode-enabled", NULL, NULL,
                          FALSE,
                          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  pspecs[PROP_FLOATING] =
    g_param_spec_boolean ("floating", NULL, NULL,
                          FALSE,
                          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  pspecs[PROP_TRANSLUCENT] =
    g_param_spec_boolean ("translucent", NULL, NULL,
                          FALSE,
                          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  /**
   * KgxWindow:handheld:
   *
   * The window has a narrow screen to itself, as on a phone: the bar goes to
   * the bottom, and what is tapped gets the size of a finger
   */
  pspecs[PROP_HANDHELD] =
    g_param_spec_boolean ("handheld", NULL, NULL,
                          FALSE,
                          G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (object_class, LAST_PROP, pspecs);

  gtk_widget_class_install_property_action (widget_class,
                                            "win.find",
                                            "search-mode-enabled");

  g_type_ensure (KGX_TYPE_EMPTY);
  g_type_ensure (KGX_TYPE_FULLSCREEN_BOX);
  g_type_ensure (KGX_TYPE_PAGES);
  g_type_ensure (KGX_TYPE_THEME_SWITCHER);

  gtk_widget_class_set_template_from_resource (widget_class,
                                               KGX_APPLICATION_PATH "kgx-window.ui");

  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, theme_switcher);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, zoom_controls);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, menu_button);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, primary_menu_popover);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, tab_button);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, new_tab_button);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, tab_bar);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, tab_overview);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, pages);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, settings_binds);
  gtk_widget_class_bind_template_child_private (widget_class, KgxWindow, surface_binds);

  gtk_widget_class_bind_template_callback (widget_class, fullscreened_changed);
  gtk_widget_class_bind_template_callback (widget_class, content_or_empty);
  gtk_widget_class_bind_template_callback (widget_class, zoom);
  gtk_widget_class_bind_template_callback (widget_class, create_tearoff_host);
  gtk_widget_class_bind_template_callback (widget_class, maybe_close_window);
  gtk_widget_class_bind_template_callback (widget_class, status_changed);
  gtk_widget_class_bind_template_callback (widget_class, ringing_changed);
  gtk_widget_class_bind_template_callback (widget_class, extra_drag_drop);
  gtk_widget_class_bind_template_callback (widget_class, create_tab_cb);
  gtk_widget_class_bind_template_callback (widget_class, update_handheld);
  gtk_widget_class_bind_template_callback (widget_class, breakpoint_applied);
  gtk_widget_class_bind_template_callback (widget_class, breakpoint_unapplied);
  gtk_widget_class_bind_template_callback (widget_class, wide_applied);
  gtk_widget_class_bind_template_callback (widget_class, wide_unapplied);

  gtk_widget_class_bind_template_callback (widget_class, kgx_gtk_settings_for_display);
  gtk_widget_class_bind_template_callback (widget_class, kgx_text_or_fallback);
  gtk_widget_class_bind_template_callback (widget_class, kgx_bool_and);
  gtk_widget_class_bind_template_callback (widget_class, kgx_format_percentage);
  gtk_widget_class_bind_template_callback (widget_class, kgx_decoration_layout_is_inverted);
  gtk_widget_class_bind_template_callback (widget_class, kgx_file_as_subtitle);

  gtk_widget_class_install_action (widget_class, "tab.close", NULL, close_tab_activated);
  gtk_widget_class_install_action (widget_class, "tab.detach", NULL, detach_tab_activated);

  gtk_widget_class_install_action (widget_class,
                                   "win.new-window",
                                   NULL,
                                   new_activated);
  gtk_widget_class_install_action (widget_class,
                                   "win.new-tab",
                                   NULL,
                                   new_tab_activated);
  gtk_widget_class_install_action (widget_class,
                                   "win.close-tab",
                                   NULL,
                                   close_tab_activated);
  gtk_widget_class_install_action (widget_class,
                                   "win.about",
                                   NULL,
                                   about_activated);
  gtk_widget_class_install_action (widget_class,
                                   "win.show-tabs",
                                   NULL,
                                   tab_switcher_activated);
  gtk_widget_class_install_action (widget_class,
                                   "win.show-tabs-desktop",
                                   NULL,
                                   tab_switcher_activated);
  gtk_widget_class_install_action (widget_class,
                                   "win.show-preferences-window",
                                   NULL,
                                   show_preferences_window_activated);

  gtk_widget_class_install_action (widget_class,
                                   "win.fullscreen",
                                   NULL,
                                   (GtkWidgetActionActivateFunc) gtk_window_fullscreen);
  gtk_widget_class_install_action (widget_class,
                                   "win.unfullscreen",
                                   NULL,
                                   (GtkWidgetActionActivateFunc) gtk_window_unfullscreen);
}


static gboolean
state_to_floating (GBinding     *binding,
                   const GValue *from_value,
                   GValue       *to_value,
                   gpointer      user_data)
{
  GdkToplevelState state = g_value_get_flags (from_value);

  g_value_set_boolean (to_value,
                       !((state & (GDK_TOPLEVEL_STATE_FULLSCREEN |
                                   GDK_TOPLEVEL_STATE_MAXIMIZED |
                                   GDK_TOPLEVEL_STATE_TILED |
                                   GDK_TOPLEVEL_STATE_TOP_TILED |
                                   GDK_TOPLEVEL_STATE_RIGHT_TILED |
                                   GDK_TOPLEVEL_STATE_BOTTOM_TILED |
                                   GDK_TOPLEVEL_STATE_LEFT_TILED)) > 0));

  return TRUE;
}


#ifdef HAVE_PRIEL
/* There is seldom a keyboard with a phone */
static GMenuModel *
copy_menu_without_shortcuts (GMenuModel *model)
{
  GMenu *copy = g_menu_new ();

  for (int i = 0; i < g_menu_model_get_n_items (model); i++) {
    g_autoptr (GMenuModel) section =
      g_menu_model_get_item_link (model, i, G_MENU_LINK_SECTION);
    g_autoptr (GMenuItem) item = g_menu_item_new_from_model (model, i);
    g_autofree char *action = NULL;

    g_menu_model_get_item_attribute (model, i, G_MENU_ATTRIBUTE_ACTION, "s", &action);
    if (g_strcmp0 (action, "app.shortcuts") == 0) {
      continue;
    }

    if (section) {
      g_autoptr (GMenuModel) section_copy = copy_menu_without_shortcuts (section);

      g_menu_item_set_section (item, section_copy);
    }
    g_menu_append_item (copy, item);
  }

  return G_MENU_MODEL (copy);
}


/* What the menu has of the window's actions, by the names in the class. "Show All Tabs" is not for
 * a phone, it has a button */
static const char *sheet_actions[] = {
  "new-window",
  "fullscreen",
  "show-preferences-window",
  "about",
};


/* The height of a window that has room for the whole main menu */
#define MENU_POPOVER_MIN_HEIGHT 480


static void
sheet_action_activated (GSimpleAction *action,
                        GVariant      *parameter,
                        KgxWindow     *self)
{
  g_autofree char *name =
    g_strconcat ("win.", g_action_get_name (G_ACTION (action)), NULL);

  gtk_widget_activate_action (GTK_WIDGET (self), name, NULL);
}


/* The sheet looks for action groups, and does not see the actions of a widget's class */
static GSimpleActionGroup *
create_sheet_actions (KgxWindow *self)
{
  GSimpleActionGroup *group = g_simple_action_group_new ();

  for (size_t i = 0; i < G_N_ELEMENTS (sheet_actions); i++) {
    g_autoptr (GSimpleAction) action = g_simple_action_new (sheet_actions[i], NULL);

    g_signal_connect_object (action, "activate",
                             G_CALLBACK (sheet_action_activated), self,
                             G_CONNECT_DEFAULT);
    g_action_map_add_action (G_ACTION_MAP (group), G_ACTION (action));
  }

  if (gtk_window_is_fullscreen (GTK_WINDOW (self))) {
    g_action_map_remove_action (G_ACTION_MAP (group), "fullscreen");
  }

  return group;
}


static void
menu_sheet_closed (PrielMenuSheet *sheet,
                   KgxWindow      *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  GtkPopoverMenu *popover = GTK_POPOVER_MENU (priv->primary_menu_popover);

  priel_menu_sheet_set_custom_child (sheet, "theme-switcher", NULL);
  priel_menu_sheet_set_custom_child (sheet, "zoom-controls", NULL);
  gtk_popover_menu_add_child (popover, priv->theme_switcher, "theme-switcher");
  gtk_popover_menu_add_child (popover, priv->zoom_controls, "zoom-controls");

  gtk_menu_button_popdown (GTK_MENU_BUTTON (priv->menu_button));
}


/* A phone on its side is wide, but too low for the popover, most of all with the
 * keyboard open: the popover keeps the few rows it began with. */
static gboolean
wants_menu_sheet (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);

  return priv->handheld ||
         (!priv->floating &&
          gtk_widget_get_height (GTK_WIDGET (self)) < MENU_POPOVER_MIN_HEIGHT);
}


/* GTK calls this before each opening. Without a popover the button leaves it to us */
static void
create_main_menu (GtkMenuButton *button,
                  gpointer       user_data)
{
  KgxWindow *self = KGX_WINDOW (user_data);
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  GtkPopoverMenu *popover = GTK_POPOVER_MENU (priv->primary_menu_popover);
  g_autoptr (GMenuModel) model = NULL;
  g_autoptr (GSimpleActionGroup) actions = NULL;
  AdwDialog *sheet;

  if (!wants_menu_sheet (self)) {
    if (!gtk_menu_button_get_popover (button)) {
      gtk_menu_button_set_popover (button, priv->primary_menu_popover);
    }
    return;
  }

  gtk_menu_button_set_popover (button, NULL);
  gtk_popover_menu_remove_child (popover, priv->theme_switcher);
  gtk_popover_menu_remove_child (popover, priv->zoom_controls);

  model = copy_menu_without_shortcuts (gtk_popover_menu_get_menu_model (popover));
  sheet = priel_menu_sheet_new (model);
  adw_dialog_set_title (sheet, _("Main Menu"));
  actions = create_sheet_actions (self);
  priel_menu_sheet_add_action_group (PRIEL_MENU_SHEET (sheet), "win", G_ACTION_GROUP (actions));
  priel_menu_sheet_set_custom_child (PRIEL_MENU_SHEET (sheet), "theme-switcher", priv->theme_switcher);
  priel_menu_sheet_set_custom_child (PRIEL_MENU_SHEET (sheet), "zoom-controls", priv->zoom_controls);
  g_signal_connect_object (sheet, "closed", G_CALLBACK (menu_sheet_closed), self, G_CONNECT_DEFAULT);
  adw_dialog_present (sheet, GTK_WIDGET (self));
}
#endif


static void
kgx_window_init (KgxWindow *self)
{
  KgxWindowPrivate *priv = kgx_window_get_instance_private (self);
  GType drop_types[] = { GDK_TYPE_FILE_LIST, G_TYPE_STRING };
  g_autoptr (GtkWindowGroup) group = NULL;

  #ifdef HAVE_PRIEL
  /* The style of KGX_WINDOW_STYLE_TOUCH */
  priel_init ();
  #endif

  gtk_widget_init_template (GTK_WIDGET (self));

  g_binding_group_bind (priv->settings_binds, "theme",
                        priv->theme_switcher, "theme",
                        G_BINDING_SYNC_CREATE | G_BINDING_BIDIRECTIONAL);

  g_binding_group_bind_full (priv->surface_binds, "state",
                             self, "floating",
                             G_BINDING_SYNC_CREATE,
                             state_to_floating, NULL, NULL, NULL);

  #ifdef HAVE_PRIEL
  /* The button lets go of it on a phone */
  g_object_ref (priv->primary_menu_popover);
  gtk_menu_button_set_create_popup_func (GTK_MENU_BUTTON (priv->menu_button),
                                         create_main_menu, self, NULL);
  #endif

  #ifdef IS_DEVEL
  gtk_widget_add_css_class (GTK_WIDGET (self), "devel");
  #endif

  /* Note this unfortunately doesn't allow us to workaround the portal
     situation, but hopefully dropping folders on tabs is relatively rare */
  adw_tab_bar_setup_extra_drop_target (ADW_TAB_BAR (priv->tab_bar),
                                       GDK_ACTION_COPY,
                                       drop_types,
                                       G_N_ELEMENTS (drop_types));
  adw_tab_overview_setup_extra_drop_target (ADW_TAB_OVERVIEW (priv->tab_overview),
                                            GDK_ACTION_COPY,
                                            drop_types,
                                            G_N_ELEMENTS (drop_types));

  fullscreened_changed (self);

  group = gtk_window_group_new ();
  gtk_window_group_add_window (group, GTK_WINDOW (self));
}


/**
 * kgx_window_get_working_dir:
 * @self: the #KgxWindow
 *
 * Get the working directory path of this window, used to open new windows
 * in the same directory
 *
 * Returns: (transfer full):
 */
GFile *
kgx_window_get_working_dir (KgxWindow *self)
{
  KgxWindowPrivate *priv;
  GFile *file = NULL;

  g_return_val_if_fail (KGX_IS_WINDOW (self), NULL);

  priv = kgx_window_get_instance_private (self);

  g_object_get (priv->pages, "path", &file, NULL);

  return file;
}


/**
 * kgx_window_add_tab:
 * @self: the #KgxWindow
 * @tab: (transfer none): a #KgxTab
 *
 * Adopt a (currently unowned) tab into @self, and present it
 */
void
kgx_window_add_tab (KgxWindow *self,
                    KgxTab    *tab)
{
  KgxWindowPrivate *priv;

  g_return_if_fail (KGX_IS_WINDOW (self));
  g_return_if_fail (KGX_IS_TAB (tab));

  priv = kgx_window_get_instance_private (self);

  kgx_pages_add_page (KGX_PAGES (priv->pages), tab);
  kgx_pages_focus_page (KGX_PAGES (priv->pages), tab);
}
