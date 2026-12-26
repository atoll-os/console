/* test-window.c
 *
 * Copyright 2026 Zander Brown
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

#include <adwaita.h>
#ifdef HAVE_PRIEL
#include <priel.h>
#endif

#include "kgx-application.h"
#include "kgx-ignore-deprecations.h"
#include "kgx-locale.h"
#include "kgx-settings.h"
#include "kgx-test-gtk-utils.h"
#include "kgx-test-utils.h"

#include "kgx-select-dialog.h"
#include "kgx-window.h"


#define KGX_TYPE_TEST_TAB (kgx_test_tab_get_type ())
G_DECLARE_FINAL_TYPE (KgxTestTab, kgx_test_tab, KGX, TEST_TAB, KgxTab)


struct _KgxTestTab {
  KgxTab parent;
};


G_DEFINE_FINAL_TYPE (KgxTestTab, kgx_test_tab, KGX_TYPE_TAB)


static void
kgx_test_tab_class_init (KgxTestTabClass *klass)
{

}


static void
kgx_test_tab_init (KgxTestTab *self)
{

}


static void
test_window_new_destroy (void)
{
  KgxWindow *window = g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));

  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  g_test_message ("Display: %s",
                  G_OBJECT_TYPE_NAME (gtk_root_get_display (GTK_ROOT (window))));
  g_test_message ("Surface: %s",
                  G_OBJECT_TYPE_NAME (gtk_native_get_surface (GTK_NATIVE (window))));
  g_test_message ("Renderer: %s",
                  G_OBJECT_TYPE_NAME (gtk_native_get_renderer (GTK_NATIVE (window))));

  kgx_test_save_screenshot (GTK_WIDGET (window), "window.png");

  /* GTK's list of windows owns the first reference and only lets go here.
   * Without it the freed window stays in the list, for a later test's popover */
  gtk_window_destroy (GTK_WINDOW (window));
  g_assert_cmpuint (g_list_model_get_n_items (gtk_window_get_toplevels ()), ==, 0);

  g_assert_finalize_object (window);
}


static void
test_window_search_mode (void)
{
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  gboolean enabled;

  g_object_get (window, "search-mode-enabled", &enabled, NULL);
  g_assert_false (enabled);

  kgx_test_property_notify (window, "search-mode-enabled", TRUE, FALSE);

  gtk_widget_activate_action (GTK_WIDGET (window), "win.find", NULL);

  g_object_get (window, "search-mode-enabled", &enabled, NULL);
  g_assert_true (enabled);

  gtk_widget_activate_action (GTK_WIDGET (window), "win.find", NULL);

  g_object_get (window, "search-mode-enabled", &enabled, NULL);
  g_assert_false (enabled);

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_settings_direct (void)
{
  g_autoptr (KgxSettings) settings_a = g_object_new (KGX_TYPE_SETTINGS, NULL);
  g_autoptr (KgxSettings) settings_b = g_object_new (KGX_TYPE_SETTINGS, NULL);
  g_autoptr (KgxWindow) window_a =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  g_autoptr (KgxWindow) window_b =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW,
                                "settings", settings_a,
                                NULL));
  g_autoptr (KgxSettings) settings_res = NULL;

  g_object_get (window_a, "settings", &settings_res, NULL);
  g_assert_null (settings_res);

  g_object_get (window_b, "settings", &settings_res, NULL);
  g_assert_nonnull (settings_res);
  g_assert_true (settings_res == settings_a);

  kgx_test_property_notify (window_a, "settings", settings_a, settings_b);

  gtk_window_destroy (GTK_WINDOW (window_a));
  gtk_window_destroy (GTK_WINDOW (window_b));
}


static void
test_window_floating (void)
{
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  gboolean floating;

  g_object_get (window, "floating", &floating, NULL);
  g_assert_false (floating);

  kgx_test_property_notify (window, "floating", TRUE, FALSE);

  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  if (kgx_test_is_on_x11 (GTK_WIDGET (window))) {
    g_test_skip ("Running on X11, giving up.");
    return;
  }

  g_assert_false (gtk_window_is_maximized (GTK_WINDOW (window)));

  g_object_get (window, "floating", &floating, NULL);
  g_assert_true (floating);

  kgx_test_flush_widget (GTK_WIDGET (window));
  gtk_window_maximize (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  g_assert_true (gtk_window_is_maximized (GTK_WINDOW (window)));

  g_object_get (window, "floating", &floating, NULL);
  g_assert_false (floating);

  gtk_window_destroy (GTK_WINDOW (window));
}


static GtkWidget *
find_header_bar (GtkWidget *widget)
{
  if (ADW_IS_HEADER_BAR (widget) &&
      gtk_widget_get_ancestor (widget, g_type_from_name ("KgxFullscreenBox"))) {
    return widget;
  }

  for (GtkWidget *child = gtk_widget_get_first_child (widget);
       child;
       child = gtk_widget_get_next_sibling (child)) {
    GtkWidget *found = find_header_bar (child);

    if (found) {
      return found;
    }
  }

  return NULL;
}


static gboolean
header_bar_is_at_bottom (KgxWindow *window)
{
  GtkWidget *bar = find_header_bar (GTK_WIDGET (window));
  graphene_rect_t bounds;

  g_assert_nonnull (bar);
  g_assert_true (gtk_widget_compute_bounds (bar, GTK_WIDGET (window), &bounds));

  return bounds.origin.y > gtk_widget_get_height (GTK_WIDGET (window)) / 2;
}


static void
test_window_handheld (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  gboolean handheld;

  gtk_window_set_default_size (GTK_WINDOW (window), 360, 600);
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  /* Narrow, but one of several windows on a desktop */
  g_object_set (window, "floating", TRUE, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_object_get (window, "handheld", &handheld, NULL);
  g_assert_false (handheld);
  g_assert_false (header_bar_is_at_bottom (window));

  /* The only one, as on a phone */
  g_object_set (window, "floating", FALSE, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_object_get (window, "handheld", &handheld, NULL);
  g_assert_true (handheld);
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "handheld"));
  g_assert_true (header_bar_is_at_bottom (window));

  /* Wide: the phone lies on its side, or it was no phone */
  g_object_set (window, "width-request", 460, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_object_get (window, "handheld", &handheld, NULL);
  g_assert_false (handheld);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "handheld"));
  g_assert_false (header_bar_is_at_bottom (window));

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
resize_height (GtkWidget *window, int height)
{
  gtk_window_set_default_size (GTK_WINDOW (window), 780, height);
  for (int i = 0; i < 200 && ABS (gtk_widget_get_height (window) - height) > 20; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (window);
  }
  g_assert_cmpint (ABS (gtk_widget_get_height (window) - height), <=, 20);
  kgx_test_flush_widget (window);
}


static int
minimum_height (GtkWidget *widget)
{
  int minimum;

  gtk_widget_measure (widget, GTK_ORIENTATION_VERTICAL, -1, &minimum, NULL, NULL, NULL);

  return minimum;
}


static GtkWidget *
find_label (GtkWidget *widget, const char *text)
{
  if (GTK_IS_LABEL (widget) && g_strcmp0 (gtk_label_get_text (GTK_LABEL (widget)), text) == 0) {
    return widget;
  }

  for (GtkWidget *child = gtk_widget_get_first_child (widget);
       child;
       child = gtk_widget_get_next_sibling (child)) {
    GtkWidget *found = find_label (child, text);

    if (found) {
      return found;
    }
  }

  return NULL;
}


/* What the keyboard leaves of a phone on its side: 130px, and 114px with a text
 * size of 150 %. A window that needs more has its last lines, where one types,
 * under the keyboard, or its header bar out of sight */
static void
test_window_low (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  g_autoptr (GtkCssProvider) style = gtk_css_provider_new ();
  g_autoptr (GFile) path = g_file_new_for_path ("/tmp");
  GtkSettings *settings = gtk_settings_get_default ();
  GtkWidget *widget = GTK_WIDGET (window);
  GtkWidget *content = adw_application_window_get_content (ADW_APPLICATION_WINDOW (window));
  GtkWidget *overview = GTK_WIDGET (gtk_widget_get_template_child (widget, KGX_TYPE_WINDOW, "tab_overview"));
  GtkWidget *tab_button = GTK_WIDGET (gtk_widget_get_template_child (widget, KGX_TYPE_WINDOW, "tab_button"));
  GtkWidget *tab_bar = GTK_WIDGET (gtk_widget_get_template_child (widget, KGX_TYPE_WINDOW, "tab_bar"));
  GtkWidget *entry = NULL;

  gtk_css_provider_load_from_resource (style, KGX_APPLICATION_PATH "style.css");
  gtk_style_context_add_provider_for_display (gtk_widget_get_display (widget),
                                              GTK_STYLE_PROVIDER (style),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  g_object_set (settings, "gtk-enable-animations", FALSE, NULL);

  /* Two tabs: a bar with them would take a third of the room */
  for (int i = 0; i < 2; i++) {
    GtkWidget *tab = g_object_new (KGX_TYPE_TEST_TAB,
                                   "application", app,
                                   "tab-title", "vim",
                                   "tab-path", path,
                                   NULL);
    GtkWidget *stack = GTK_WIDGET (gtk_widget_get_template_child (tab, KGX_TYPE_TAB, "stack"));
    GtkWidget *terminal = gtk_scrolled_window_new ();

    gtk_stack_add_child (GTK_STACK (stack), terminal);
    gtk_stack_set_visible_child (GTK_STACK (stack), terminal);
    kgx_window_add_tab (window, KGX_TAB (tab));
    entry = GTK_WIDGET (gtk_widget_get_template_child (tab, KGX_TYPE_TAB, "search_entry"));
  }

  gtk_window_set_default_size (GTK_WINDOW (window), 780, 330);
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (widget);
  g_assert_false (gtk_widget_has_css_class (widget, "low"));
  g_assert_false (gtk_widget_get_visible (tab_button));
  g_assert_true (gtk_widget_get_visible (tab_bar));

  g_object_set (window, "search-mode-enabled", TRUE, NULL);
  gtk_widget_grab_focus (entry);
  kgx_test_flush_widget (widget);
  g_assert_true (gtk_widget_is_ancestor (gtk_window_get_focus (GTK_WINDOW (window)), entry));

  /* X11 takes a few pixels away */
  resize_height (widget, 140);
  g_assert_true (gtk_widget_has_css_class (widget, "low"));
  g_assert_true (gtk_widget_get_visible (tab_button));
  g_assert_false (gtk_widget_get_visible (tab_bar));
  g_assert_cmpint (minimum_height (widget), <=, 114);
  g_assert_cmpint (minimum_height (content), <=, 130);

  g_object_set (settings, "gtk-xft-dpi", 144 * PANGO_SCALE, NULL);
  for (int i = 0; i < 100 && minimum_height (content) > 114; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (widget);
  }
  g_assert_cmpint (minimum_height (content), <=, 114);
  /* With a taller font than here the directory is what does not fit */
  g_assert_cmpint (minimum_height (find_label (widget, "/tmp")), <=, 1);

  /* The keyboard closes when the entry loses the focus */
  g_assert_true (gtk_widget_is_ancestor (gtk_window_get_focus (GTK_WINDOW (window)), entry));

  /* The button for a new tab is there with the overview only */
  g_assert_false (adw_tab_overview_get_enable_new_tab (ADW_TAB_OVERVIEW (overview)));

  gtk_settings_reset_property (settings, "gtk-xft-dpi");
  resize_height (widget, 330);
  for (int i = 0; i < 100 && gtk_widget_has_css_class (widget, "low"); i++) {
    g_usleep (10000);
    kgx_test_flush_widget (widget);
  }
  g_assert_false (gtk_widget_has_css_class (widget, "low"));
  g_assert_false (gtk_widget_get_visible (tab_button));
  g_assert_true (gtk_widget_get_visible (tab_bar));
  adw_tab_overview_set_open (ADW_TAB_OVERVIEW (overview), TRUE);
  g_assert_true (adw_tab_overview_get_enable_new_tab (ADW_TAB_OVERVIEW (overview)));
  adw_tab_overview_set_open (ADW_TAB_OVERVIEW (overview), FALSE);

  gtk_settings_reset_property (settings, "gtk-enable-animations");
  gtk_style_context_remove_provider_for_display (gtk_widget_get_display (widget),
                                                 GTK_STYLE_PROVIDER (style));
  gtk_window_destroy (GTK_WINDOW (window));
}


#ifdef HAVE_PRIEL
static gboolean
has_action (GMenuModel *model, const char *name)
{
  for (int i = 0; i < g_menu_model_get_n_items (model); i++) {
    g_autoptr (GMenuModel) section =
      g_menu_model_get_item_link (model, i, G_MENU_LINK_SECTION);
    g_autofree char *action = NULL;

    g_menu_model_get_item_attribute (model, i, G_MENU_ATTRIBUTE_ACTION, "s", &action);
    if (g_strcmp0 (action, name) == 0 || (section && has_action (section, name))) {
      return TRUE;
    }
  }

  return FALSE;
}


static void
test_window_menu_sheet (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  GtkWidget *button, *zoom, *popover, *label;
  AdwDialog *sheet;

  button = GTK_WIDGET (gtk_widget_get_template_child (GTK_WIDGET (window), KGX_TYPE_WINDOW, "menu_button"));
  zoom = GTK_WIDGET (gtk_widget_get_template_child (GTK_WIDGET (window), KGX_TYPE_WINDOW, "zoom_controls"));
  popover = GTK_WIDGET (gtk_menu_button_get_popover (GTK_MENU_BUTTON (button)));

  gtk_window_set_default_size (GTK_WINDOW (window), 360, 600);
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_object_set (window, "floating", FALSE, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));

  /* A phone: a sheet, with the widgets of the menu */
  gtk_menu_button_popup (GTK_MENU_BUTTON (button));
  kgx_test_flush_widget (GTK_WIDGET (window));
  sheet = adw_application_window_get_visible_dialog (ADW_APPLICATION_WINDOW (window));
  g_assert_true (PRIEL_IS_MENU_SHEET (sheet));
  g_assert_true (has_action (priel_menu_sheet_get_menu_model (PRIEL_MENU_SHEET (sheet)), "win.about"));
  g_assert_false (has_action (priel_menu_sheet_get_menu_model (PRIEL_MENU_SHEET (sheet)), "app.shortcuts"));
  g_assert_true (gtk_widget_is_ancestor (zoom, GTK_WIDGET (sheet)));

  /* Its entries find the actions of the window's class */
  label = find_label (GTK_WIDGET (sheet), "About Console");
  g_assert_nonnull (label);
  g_assert_true (gtk_widget_is_sensitive (label));

  /* They go back, and a wide window has its popover */
  adw_dialog_force_close (sheet);
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_assert_true (gtk_widget_is_ancestor (zoom, popover));
  g_assert_false (gtk_menu_button_get_active (GTK_MENU_BUTTON (button)));

  g_object_set (window, "width-request", 460, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  /* No frame with it: GDK for X11 warns about the timings of the two surfaces */
  gtk_menu_button_popup (GTK_MENU_BUTTON (button));
  g_assert_null (adw_application_window_get_visible_dialog (ADW_APPLICATION_WINDOW (window)));
  g_assert_true (GTK_WIDGET (gtk_menu_button_get_popover (GTK_MENU_BUTTON (button))) == popover);
  g_assert_true (gtk_widget_get_visible (popover));
  gtk_menu_button_popdown (GTK_MENU_BUTTON (button));

  gtk_window_destroy (GTK_WINDOW (window));
}


/* A phone on its side: wide, and too low for the popover */
static void
test_window_menu_sheet_low (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  GtkWidget *button;
  AdwDialog *sheet;
  gboolean handheld;

  button = GTK_WIDGET (gtk_widget_get_template_child (GTK_WIDGET (window), KGX_TYPE_WINDOW, "menu_button"));

  gtk_window_set_default_size (GTK_WINDOW (window), 780, 328);
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_object_set (window, "floating", FALSE, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_object_get (window, "handheld", &handheld, NULL);
  g_assert_false (handheld);

  gtk_menu_button_popup (GTK_MENU_BUTTON (button));
  kgx_test_flush_widget (GTK_WIDGET (window));
  sheet = adw_application_window_get_visible_dialog (ADW_APPLICATION_WINDOW (window));
  g_assert_true (PRIEL_IS_MENU_SHEET (sheet));
  adw_dialog_force_close (sheet);
  kgx_test_flush_widget (GTK_WIDGET (window));

  /* A desktop's window keeps the popover, however low it is */
  g_object_set (window, "floating", TRUE, NULL);
  gtk_menu_button_popup (GTK_MENU_BUTTON (button));
  g_assert_null (adw_application_window_get_visible_dialog (ADW_APPLICATION_WINDOW (window)));
  g_assert_nonnull (gtk_menu_button_get_popover (GTK_MENU_BUTTON (button)));
  gtk_menu_button_popdown (GTK_MENU_BUTTON (button));

  gtk_window_destroy (GTK_WINDOW (window));
}
#endif


#ifdef HAVE_PRIEL
/* The buttons of the header bars in WIDGET, with their border: what a finger hits */
static void
collect_buttons (GtkWidget *widget, GPtrArray *buttons)
{
  if (!gtk_widget_get_mapped (widget)) {
    return;
  }

  if (GTK_IS_BUTTON (widget)) {
    if (gtk_widget_get_ancestor (widget, ADW_TYPE_HEADER_BAR)) {
      g_ptr_array_add (buttons, widget);
    }
    return;
  }

  for (GtkWidget *child = gtk_widget_get_first_child (widget);
       child;
       child = gtk_widget_get_next_sibling (child)) {
    collect_buttons (child, buttons);
  }
}


static void
assert_header_buttons (GtkWidget *widget, guint n_buttons, gboolean touch)
{
  g_autoptr (GPtrArray) buttons = g_ptr_array_new ();

  /* A dialog has its buttons a few frames after it is presented */
  collect_buttons (widget, buttons);
  for (int i = 0; i < 100 && buttons->len < n_buttons; i++) {
    kgx_test_flush_widget (widget);
    g_ptr_array_set_size (buttons, 0);
    collect_buttons (widget, buttons);
  }
  for (guint i = 0; i < buttons->len; i++) {
    GtkWidget *button = g_ptr_array_index (buttons, i);
    graphene_rect_t bounds;

    g_assert_true (gtk_widget_compute_bounds (button, button, &bounds));
    g_test_message ("%s in %s: %gx%g",
                    gtk_widget_get_tooltip_text (button) ?: "-",
                    G_OBJECT_TYPE_NAME (gtk_widget_get_parent (button)),
                    bounds.size.width, bounds.size.height);
    if (touch) {
      g_assert_cmpfloat (bounds.size.width, >=, 44);
      g_assert_cmpfloat (bounds.size.height, ==, 44);
    } else {
      g_assert_cmpfloat (bounds.size.height, ==, 34);
    }
  }

  g_assert_cmpuint (buttons->len, ==, n_buttons);
}


static int
header_bar_height (GtkWidget *window)
{
  return gtk_widget_get_height (find_header_bar (window));
}


/* X11 may give a few pixels more or less */
static void
resize (GtkWidget *window, int width)
{
  gtk_window_set_default_size (GTK_WINDOW (window), width, 600);
  for (int i = 0; i < 200 && ABS (gtk_widget_get_width (window) - width) > 20; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (window);
  }
  g_assert_cmpint (ABS (gtk_widget_get_width (window) - width), <=, 20);
  kgx_test_flush_widget (window);
}


static void
assert_target (GtkWidget *widget, int size)
{
  graphene_rect_t bounds;

  g_assert_true (gtk_widget_compute_bounds (widget, widget, &bounds));
  g_test_message ("%s: %gx%g", G_OBJECT_TYPE_NAME (widget), bounds.size.width, bounds.size.height);
  g_assert_cmpfloat (bounds.size.width, >=, size);
  g_assert_cmpfloat (bounds.size.height, ==, size);
}


/* The entry of the search bar, the cross in it and the two buttons after it */
static void
test_window_touch_search (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  g_autoptr (GtkCssProvider) style = gtk_css_provider_new ();
  GtkWidget *widget = GTK_WIDGET (window);
  GtkWidget *tab = g_object_new (KGX_TYPE_TEST_TAB, "application", app, NULL);
  GtkWidget *entry = GTK_WIDGET (gtk_widget_get_template_child (tab, KGX_TYPE_TAB, "search_entry"));
  GtkWidget *bar = GTK_WIDGET (gtk_widget_get_template_child (tab, KGX_TYPE_TAB, "search_bar"));
  GtkWidget *previous, *next, *clear;
  int height;

  gtk_css_provider_load_from_resource (style, KGX_APPLICATION_PATH "style.css");
  gtk_style_context_add_provider_for_display (gtk_widget_get_display (widget),
                                              GTK_STYLE_PROVIDER (style),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  g_object_set (gtk_widget_get_settings (widget), "gtk-enable-animations", FALSE, NULL);

  kgx_window_add_tab (window, KGX_TAB (tab));
  gtk_window_set_default_size (GTK_WINDOW (window), 780, 600);
  gtk_window_present (GTK_WINDOW (window));
  g_object_set (window, "search-mode-enabled", TRUE, NULL);
  gtk_editable_set_text (GTK_EDITABLE (entry), "text");
  for (int i = 0; i < 100 && gtk_widget_get_height (bar) < 46; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (widget);
  }

  previous = gtk_widget_get_next_sibling (entry);
  next = gtk_widget_get_next_sibling (previous);
  clear = gtk_widget_get_last_child (entry);
  g_assert_true (GTK_IS_BUTTON (previous));
  g_assert_true (GTK_IS_BUTTON (next));
  g_assert_true (GTK_IS_IMAGE (clear));

  assert_target (entry, 34);
  assert_target (previous, 34);
  assert_target (next, 34);
  height = gtk_widget_get_height (bar);

  resize (widget, 360);
  assert_target (entry, 44);
  assert_target (previous, 44);
  assert_target (next, 44);
  assert_target (clear, 44);
  /* It looks as before */
  g_assert_cmpint (gtk_widget_get_height (bar), ==, height);

  resize (widget, 780);
  assert_target (entry, 34);
  assert_target (next, 34);

  gtk_settings_reset_property (gtk_widget_get_settings (widget),
                               "gtk-enable-animations");
  gtk_style_context_remove_provider_for_display (gtk_widget_get_display (widget),
                                                 GTK_STYLE_PROVIDER (style));
  gtk_window_destroy (GTK_WINDOW (window));
}


/* A phone upright, on its side and upright again */
static void
test_window_touch (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  g_autoptr (GtkCssProvider) style = gtk_css_provider_new ();
  GtkWidget *widget = GTK_WIDGET (window);
  AdwDialog *dialog;
  int height;

  /* The application loads it when it starts */
  gtk_css_provider_load_from_resource (style, KGX_APPLICATION_PATH "style.css");
  gtk_style_context_add_provider_for_display (gtk_widget_get_display (widget),
                                              GTK_STYLE_PROVIDER (style),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  g_object_set (gtk_widget_get_settings (widget),
                "gtk-decoration-layout", ":close",
                NULL);

  gtk_window_set_default_size (GTK_WINDOW (window), 360, 600);
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (widget);
  g_object_set (window, "floating", FALSE, NULL);
  kgx_test_flush_widget (widget);

  /* Find, tabs, menu, close */
  assert_header_buttons (widget, 4, TRUE);
  /* As high as with the buttons of a desktop */
  height = header_bar_height (widget);
  g_assert_cmpint (height, >=, 46);
  g_assert_cmpint (height, <=, 47);

  /* New tab instead of the tabs */
  resize (widget, 780);
  assert_header_buttons (widget, 4, FALSE);

  resize (widget, 360);
  assert_header_buttons (widget, 4, TRUE);
  g_assert_cmpint (header_bar_height (widget), ==, height);

  /* A dialog follows the window, also one that is open */
  dialog = kgx_select_dialog_new ("text", 0, NULL, 1.0);
  adw_dialog_present (dialog, widget);
  assert_header_buttons (GTK_WIDGET (dialog), 1, TRUE);
  resize (widget, 780);
  assert_header_buttons (GTK_WIDGET (dialog), 1, FALSE);
  resize (widget, 360);
  assert_header_buttons (GTK_WIDGET (dialog), 1, TRUE);
  adw_dialog_force_close (dialog);

  gtk_settings_reset_property (gtk_widget_get_settings (widget),
                               "gtk-decoration-layout");
  gtk_style_context_remove_provider_for_display (gtk_widget_get_display (widget),
                                                 GTK_STYLE_PROVIDER (style));
  gtk_window_destroy (GTK_WINDOW (window));
}
#endif


static void
test_window_translucent_direct (void)
{
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  gboolean translucent;

  g_object_get (window, "translucent", &translucent, NULL);
  g_assert_false (translucent);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  kgx_test_property_notify (window, "translucent", TRUE, FALSE);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  g_object_set (window, "translucent", TRUE, NULL);
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_translucent_derived (void)
{
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, "settings", settings, NULL));
  gboolean translucent;
  gboolean transparency;

  /* Prepare the window */
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  if (kgx_test_is_on_x11 (GTK_WIDGET (window))) {
    g_test_skip ("Running on X11, giving up.");
    return;
  }

  g_object_get (window, "translucent", &translucent, NULL);
  g_assert_false (translucent);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  g_object_get (settings, "transparency", &transparency, NULL);
  g_assert_false (transparency);

  g_assert_false (gtk_window_is_maximized (GTK_WINDOW (window)));

  /* Setting enabled, we are floating, should be translucent */
  kgx_expect_property_notify (window, "translucent");
  kgx_expect_property_notify (settings, "transparency");
  g_object_set (settings, "transparency", TRUE, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  kgx_assert_expected_notifies (settings);
  kgx_assert_expected_notifies (window);

  g_object_get (window, "translucent", &translucent, NULL);
  g_assert_true (translucent);
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  /* Maximised windows are opaque */
  kgx_expect_property_notify (window, "translucent");
  gtk_window_maximize (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_assert_true (gtk_window_is_maximized (GTK_WINDOW (window)));
  kgx_assert_expected_notifies (window);

  g_object_get (window, "translucent", &translucent, NULL);
  g_assert_false (translucent);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  /* Let the display catch up a moment */
  kgx_test_flush_widget (GTK_WIDGET (window));

  /* Back to floating, so translucent */
  kgx_expect_property_notify (window, "translucent");
  gtk_window_unmaximize (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));
  g_assert_false (gtk_window_is_maximized (GTK_WINDOW (window)));
  kgx_assert_expected_notifies (window);

  g_object_get (window, "translucent", &translucent, NULL);
  g_assert_true (translucent);
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  /* Disable setting, opaque even whilst floating */
  kgx_expect_property_notify (window, "translucent");
  kgx_expect_property_notify (settings, "transparency");
  g_object_set (settings, "transparency", FALSE, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));
  kgx_assert_expected_notifies (settings);
  kgx_assert_expected_notifies (window);

  g_object_get (window, "translucent", &translucent, NULL);
  g_assert_false (translucent);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "translucent"));

  /* We are already opaque, so maximising changes nothing */
  kgx_expect_property_not_notify (window, "translucent");
  gtk_window_maximize (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));
  kgx_assert_expected_notifies (window);

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_realize_unrealize (void)
{
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));

  gtk_widget_realize (GTK_WIDGET (window));

  gtk_widget_unrealize (GTK_WIDGET (window));

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_trigger_breakpoints_empty (void)
{
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  int width;

  gtk_window_set_default_size (GTK_WINDOW (window), 360, 200);

  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  /* Window is initally in the non-desktop size */
  gtk_window_get_default_size (GTK_WINDOW (window), &width, NULL);
  g_assert_cmpint (width, <, 400);

  /* Ideally we'd do something like assert win.show-tabs-desktop,
   * but we actually can't inspect that from outside gtk */

  /* Trigger a resize to a desktop size */
  g_object_set (window, "width-request", 460, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));

  gtk_window_get_default_size (GTK_WINDOW (window), &width, NULL);
  g_assert_cmpint (width, >, 400);

  /* Again what we want to do is check win.show-tabs-desktop, but we can't,
   * so we just hope making it here means things are completely wrong */

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_trigger_breakpoints_with_tab (void)
{
  /* TODO: Remove once libadwaita doesn't trigger this */
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("GtkPicture:keep-aspect-ratio", NULL);
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxTestTab) tab =
    g_object_new (KGX_TYPE_TEST_TAB, "application", app, NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  int width;

  g_object_ref_sink (tab);

  gtk_window_set_default_size (GTK_WINDOW (window), 360, 200);

  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (GTK_WIDGET (window));

  /* Now repeat with a tab loaded */
  kgx_window_add_tab (window, KGX_TAB (tab));

  gtk_window_get_default_size (GTK_WINDOW (window), &width, NULL);
  g_assert_cmpint (width, <, 400);

  /* To desktop size */
  g_object_set (window, "width-request", 460, NULL);
  kgx_test_flush_widget (GTK_WIDGET (window));

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_add_tab (void)
{
  /* TODO: Remove once libadwaita doesn't trigger this */
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("GtkPicture:keep-aspect-ratio", NULL);
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxTestTab) tab_a =
    g_object_new (KGX_TYPE_TEST_TAB, "application", app, NULL);
  g_autoptr (KgxTestTab) tab_b =
    g_object_new (KGX_TYPE_TEST_TAB,
                  "application", app,
                  "tab-title", "World",
                  NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));

  g_object_ref_sink (tab_a);
  g_object_ref_sink (tab_b);

  /* Default title is just the display name */
  g_assert_cmpstr (gtk_window_get_title (GTK_WINDOW (window)),
                   ==,
                   KGX_DISPLAY_NAME);

  /* Tab with no title */
  kgx_window_add_tab (window, KGX_TAB (tab_a));
  g_assert_cmpstr (gtk_window_get_title (GTK_WINDOW (window)),
                   ==,
                   KGX_DISPLAY_NAME);

  /* Tab gains a title, now it's our title */
  g_object_set (tab_a, "tab-title", "Hello", NULL);
  g_assert_cmpstr (gtk_window_get_title (GTK_WINDOW (window)), ==, "Hello");

  /* Add another tab, this time already titled */
  kgx_window_add_tab (window, KGX_TAB (tab_b));
  g_assert_cmpstr (gtk_window_get_title (GTK_WINDOW (window)), ==, "World");

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
done_ringing (GObject *object, GParamSpec *pspec, gpointer user_data)
{
  gboolean *done = user_data;

  *done = TRUE;
}


static void
test_window_ringing (void)
{
  /* TODO: Remove once libadwaita doesn't trigger this */
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("GtkPicture:keep-aspect-ratio", NULL);
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  g_autoptr (KgxTestTab) tab =
    g_object_new (KGX_TYPE_TEST_TAB,
                  "application", app,
                  "settings", settings,
                  NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  gboolean done = FALSE;

  g_object_ref_sink (tab);

  kgx_window_add_tab (window, KGX_TAB (tab));

  /* So we are initially not ringing */
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "bell"));

  /* Visual bell disabled */
  g_object_set (settings, "visual-bell", FALSE, NULL);

  /* Ring the bell */
  kgx_tab_bell (KGX_TAB (tab));

  /* Still not ringing */
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "bell"));

  /* Allow the visual bell */
  g_object_set (settings, "visual-bell", TRUE, NULL);

  /* Ring again */
  kgx_tab_bell (KGX_TAB (tab));

  /* Now we are ringing */
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "bell"));

  g_signal_connect (tab,
                    "notify::ringing", G_CALLBACK (done_ringing),
                    &done);

  /* Wait for ringing to end */
  while (!done) {
    g_main_context_iteration (NULL, TRUE);
  }

  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "bell"));

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_status (void)
{
  /* TODO: Remove once libadwaita doesn't trigger this */
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("GtkPicture:keep-aspect-ratio", NULL);
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  g_autoptr (KgxTestTab) tab =
    g_object_new (KGX_TYPE_TEST_TAB,
                  "application", app,
                  "settings", settings,
                  NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));

  g_object_ref_sink (tab);

  kgx_window_add_tab (window, KGX_TAB (tab));

  /* We are initially not root or remote */
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "root"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "remote"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "playbox"));

  g_object_set (tab, "tab-status", KGX_REMOTE, NULL);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "root"));
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "remote"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "playbox"));

  g_object_set (tab, "tab-status", KGX_PRIVILEGED, NULL);
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "root"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "remote"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "playbox"));

  g_object_set (tab, "tab-status", KGX_PLAYBOX, NULL);
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "root"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "remote"));
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "playbox"));

  g_object_set (tab, "tab-status", KGX_REMOTE | KGX_PRIVILEGED, NULL);
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "root"));
  g_assert_true (gtk_widget_has_css_class (GTK_WIDGET (window), "remote"));
  g_assert_false (gtk_widget_has_css_class (GTK_WIDGET (window), "playbox"));

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_window_get_working_dir (void)
{
  /* TODO: Remove once libadwaita doesn't trigger this */
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("GtkPicture:keep-aspect-ratio", NULL);
  g_autoptr (KgxApplication) app = g_object_new (KGX_TYPE_APPLICATION, NULL);
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  g_autoptr (GFile) file_a = g_file_new_for_uri ("https://example.com");
  g_autoptr (GFile) file_b = g_file_new_for_uri ("https://gnome.org");
  g_autoptr (KgxTestTab) tab_a =
    g_object_new (KGX_TYPE_TEST_TAB,
                  "application", app,
                  "tab-path", file_a,
                  NULL);
  g_autoptr (KgxTestTab) tab_b =
    g_object_new (KGX_TYPE_TEST_TAB,
                  "application", app,
                  "tab-path", file_b,
                  NULL);
  g_autoptr (KgxTestTab) tab_c =
    g_object_new (KGX_TYPE_TEST_TAB,
                  "application", app,
                  "tab-path", file_a,
                  NULL);
  g_autoptr (KgxWindow) window =
    g_object_ref (g_object_new (KGX_TYPE_WINDOW, NULL));
  g_autoptr (GFile) res = NULL;

  g_object_ref_sink (tab_a);
  g_object_ref_sink (tab_b);
  g_object_ref_sink (tab_c);

  res = kgx_window_get_working_dir (window);
  g_assert_null (res);

  kgx_window_add_tab (window, KGX_TAB (tab_a));
  kgx_window_add_tab (window, KGX_TAB (tab_b));

  res = kgx_window_get_working_dir (window);
  g_assert_true (g_file_equal (file_b, res));
  g_clear_object (&res);

  kgx_window_add_tab (window, KGX_TAB (tab_c));
  res = kgx_window_get_working_dir (window);
  g_assert_true (g_file_equal (file_a, res));

  gtk_window_destroy (GTK_WINDOW (window));
}


int
main (int argc, char *argv[])
{
  kgx_locale_init (KGX_LOCALE_TEST);

  gtk_test_init (&argc, &argv, NULL);

  g_test_add_func ("/kgx/window/new-destroy", test_window_new_destroy);
  g_test_add_func ("/kgx/window/settings/direct", test_window_settings_direct);
  g_test_add_func ("/kgx/window/search-mode", test_window_search_mode);
  g_test_add_func ("/kgx/window/floating", test_window_floating);
  g_test_add_func ("/kgx/window/handheld", test_window_handheld);
  g_test_add_func ("/kgx/window/low", test_window_low);
  #ifdef HAVE_PRIEL
  g_test_add_func ("/kgx/window/menu-sheet", test_window_menu_sheet);
  g_test_add_func ("/kgx/window/menu-sheet-low", test_window_menu_sheet_low);
  g_test_add_func ("/kgx/window/touch", test_window_touch);
  g_test_add_func ("/kgx/window/touch-search", test_window_touch_search);
  #endif
  g_test_add_func ("/kgx/window/translucent/direct", test_window_translucent_direct);
  g_test_add_func ("/kgx/window/translucent/derived", test_window_translucent_derived);
  g_test_add_func ("/kgx/window/realize-unrealize", test_window_realize_unrealize);
  g_test_add_func ("/kgx/window/trigger-breakpoints/empty", test_window_trigger_breakpoints_empty);
  g_test_add_func ("/kgx/window/trigger-breakpoints/with-tab", test_window_trigger_breakpoints_with_tab);
  g_test_add_func ("/kgx/window/add_tab", test_window_add_tab);
  g_test_add_func ("/kgx/window/ringing", test_window_ringing);
  g_test_add_func ("/kgx/window/status", test_window_status);
  g_test_add_func ("/kgx/window/get_working_dir", test_window_get_working_dir);

  return g_test_run ();
}
