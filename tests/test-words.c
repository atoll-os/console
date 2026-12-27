/* test-words.c
 *
 * Copyright 2026 The Atoll authors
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

/* The words of libadwaita that come from the translations of the app. With 1.10
 * these are the name and the description of the close button of a dialog, which
 * only a screen reader says */

#include "kgx-config.h"

#include <locale.h>

#include <glib/gi18n.h>

#include <adwaita.h>

#include "kgx-ignore-deprecations.h"
#include "kgx-select-dialog.h"
#include "kgx-settings.h"
#include "kgx-terminal.h"
#include "kgx-window.h"
#include "kgx-test-gtk-utils.h"


static GtkWidget *
find_close_button (GtkWidget *widget)
{
  if (GTK_IS_BUTTON (widget) && gtk_widget_has_css_class (widget, "close")) {
    return widget;
  }

  for (GtkWidget *child = gtk_widget_get_first_child (widget);
       child;
       child = gtk_widget_get_next_sibling (child)) {
    GtkWidget *found = find_close_button (child);

    if (found) {
      return found;
    }
  }

  return NULL;
}


static void
test_words_close_button (void)
{
  GtkWidget *window, *close;
  AdwDialog *dialog;

  if (g_strcmp0 (dgettext ("libadwaita", "Close"), "Schließen") != 0) {
    g_test_skip ("No German here");
    return;
  }

  window = g_object_new (ADW_TYPE_WINDOW,
                         "default-width", 360,
                         "default-height", 600,
                         "content", gtk_label_new ("Window"),
                         NULL);
  dialog = kgx_select_dialog_new ("text", 0, NULL, 1.0);
  gtk_window_present (GTK_WINDOW (window));
  adw_dialog_present (dialog, window);

  close = find_close_button (GTK_WIDGET (dialog));
  g_assert_nonnull (close);
  gtk_test_accessible_assert_property (close, GTK_ACCESSIBLE_PROPERTY_LABEL, "Schließen");
  gtk_test_accessible_assert_property (close, GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, "Fenster schließen");

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
assert_whole_labels (GtkWidget *widget)
{
  if (GTK_IS_LABEL (widget)) {
    g_test_message ("%s", gtk_label_get_text (GTK_LABEL (widget)));
    g_assert_false (pango_layout_is_ellipsized (gtk_label_get_layout (GTK_LABEL (widget))));
  }

  for (GtkWidget *child = gtk_widget_get_first_child (widget);
       child;
       child = gtk_widget_get_next_sibling (child)) {
    assert_whole_labels (child);
  }
}


/* The text size of 150 % on a phone 360 wide */
static void
test_words_large_text (void)
{
  GtkSettings *settings = gtk_settings_get_default ();
  GtkWidget *window;
  AdwDialog *dialog;

  if (g_strcmp0 (dgettext ("libadwaita", "Close"), "Schließen") != 0) {
    g_test_skip ("No German here");
    return;
  }

  g_object_set (settings,
                "gtk-xft-dpi", 144 * PANGO_SCALE,
                "gtk-decoration-layout", ":close",
                NULL);

  window = g_object_new (ADW_TYPE_WINDOW,
                         "default-width", 370,
                         "default-height", 600,
                         "content", gtk_label_new ("Window"),
                         NULL);
  dialog = kgx_select_dialog_new ("text", 0, NULL, 1.0);
  gtk_window_present (GTK_WINDOW (window));
  adw_dialog_present (dialog, window);
  for (int i = 0; i < 100 && gtk_widget_get_width (GTK_WIDGET (dialog)) == 0; i++) {
    kgx_test_flush_widget (window);
  }
  kgx_test_flush_widget (window);

  /* X11 takes a few pixels away */
  g_assert_cmpint (gtk_widget_get_width (GTK_WIDGET (dialog)), <=, 360);
  g_assert_cmpint (gtk_widget_get_width (GTK_WIDGET (dialog)), >, 340);
  assert_whole_labels (GTK_WIDGET (dialog));

  gtk_window_destroy (GTK_WINDOW (window));
  gtk_settings_reset_property (settings, "gtk-xft-dpi");
  gtk_settings_reset_property (settings, "gtk-decoration-layout");
}


/* The menu of a long press on a link, upright on the same phone */
static void
test_words_context_menu (void)
{
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("VteTerminal::window-title-changed", NULL);
  g_autoptr (KgxSettings) kgx_settings = NULL;
  GtkSettings *settings = gtk_settings_get_default ();
  GtkWidget *terminal, *menu;
  int width;

  if (g_strcmp0 (dgettext ("libadwaita", "Close"), "Schließen") != 0) {
    g_test_skip ("No German here");
    return;
  }

  g_object_set (settings, "gtk-xft-dpi", 144 * PANGO_SCALE, NULL);

  kgx_settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  terminal = g_object_ref_sink (g_object_new (KGX_TYPE_TERMINAL, "settings", kgx_settings, NULL));
  menu = vte_terminal_get_context_menu (VTE_TERMINAL (terminal));
  gtk_widget_set_parent (menu, terminal);
  gtk_widget_action_set_enabled (terminal, "term.open-link", TRUE);
  gtk_widget_action_set_enabled (terminal, "term.copy-link", TRUE);
  gtk_widget_action_set_enabled (terminal, "term.select-text", TRUE);
  gtk_widget_action_set_enabled (terminal, "term.show-in-files", TRUE);

  gtk_widget_measure (gtk_popover_get_child (GTK_POPOVER (menu)),
                      GTK_ORIENTATION_HORIZONTAL, -1, NULL, &width, NULL, NULL);
  g_test_message ("menu: %d", width);
  g_assert_cmpint (width, >, 200);
  g_assert_cmpint (width, <=, 340);

  gtk_widget_unparent (menu);
  g_object_unref (terminal);
  gtk_settings_reset_property (settings, "gtk-xft-dpi");
}


int
main (int argc, char *argv[])
{
  /* Not gtk_test_init (), which sets the locale to English. LANGUAGE needs a
   * locale other than C, and GTK takes that from the environment again */
  g_setenv ("LANGUAGE", "de", TRUE);
  g_setenv ("LC_ALL",
            setlocale (LC_ALL, "de_DE.UTF-8") ? "de_DE.UTF-8" : "en_US.UTF-8",
            TRUE);
  setlocale (LC_ALL, "");
  bindtextdomain (GETTEXT_PACKAGE, g_getenv ("KGX_TEST_LOCALEDIR"));
  bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
  textdomain (GETTEXT_PACKAGE);

  g_test_init (&argc, &argv, NULL);
  adw_init ();

  /* The template of the terminal looks it up by name */
  g_type_ensure (KGX_TYPE_WINDOW);

  g_test_add_func ("/kgx/words/close-button", test_words_close_button);
  g_test_add_func ("/kgx/words/large-text", test_words_large_text);
  g_test_add_func ("/kgx/words/context-menu", test_words_context_menu);

  return g_test_run ();
}
