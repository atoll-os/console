/* test-terminal.c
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

#include "kgx-config.h"

#include <adwaita.h>

#include "kgx-ignore-deprecations.h"
#include "kgx-settings.h"
#include "kgx-test-gtk-utils.h"
#include "kgx-test-utils.h"

#include "kgx-terminal.h"
#include "kgx-window.h"


static void
test_terminal_text_at (void)
{
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("VteTerminal::window-title-changed", NULL);
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  KgxTerminal *terminal = g_object_new (KGX_TYPE_TERMINAL, "settings", settings, NULL);
  GtkWidget *window = g_object_new (GTK_TYPE_WINDOW,
                                    "default-width", 360,
                                    "default-height", 400,
                                    "child", terminal,
                                    NULL);
  g_autoptr (GString) output = g_string_new (NULL);
  g_autofree char *text = NULL;
  double x, y;
  long rows;
  int offset = -1;

  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (window);

  /* Far more than the scrollback the text goes back to */
  for (int i = 0; i < 3000; i++) {
    g_string_append_printf (output, "übung %d\r\n", i);
  }
  g_string_append (output, "last");
  vte_terminal_set_scrollback_lines (VTE_TERMINAL (terminal), 10000);
  vte_terminal_feed (VTE_TERMINAL (terminal), output->str, output->len);

  for (int i = 0; i < 100 && !text; i++) {
    g_autofree char *now = NULL;

    g_usleep (10000);
    kgx_test_flush_widget (window);
    now = vte_terminal_get_text_format (VTE_TERMINAL (terminal), VTE_FORMAT_TEXT);
    if (now && strstr (now, "last")) {
      text = g_steal_pointer (&now);
    }
  }
  g_assert_nonnull (text);
  g_clear_pointer (&text, g_free);

  /* The line above the last one, on its number */
  rows = vte_terminal_get_row_count (VTE_TERMINAL (terminal));
  x = 6.5 * vte_terminal_get_char_width (VTE_TERMINAL (terminal));
  y = (rows - 1.5) * vte_terminal_get_char_height (VTE_TERMINAL (terminal));

  text = kgx_terminal_dup_text_at (terminal, x, y, &offset);

  g_assert_true (g_str_has_suffix (text, "\nübung 2999\nlast"));
  g_assert_cmpstr (g_utf8_offset_to_pointer (text, offset), ==, "2999\nlast");
  g_assert_null (strstr (text, "übung 1500\n"));
  g_assert_nonnull (strstr (text, "übung 2500\n"));

  gtk_window_destroy (GTK_WINDOW (window));
}


/* As VTE does it */
static void
point_menu (GtkPopover *menu, gboolean is_touch, int x, int y)
{
  gtk_popover_set_has_arrow (menu, is_touch);
  gtk_popover_set_position (menu, is_touch ? GTK_POS_TOP : GTK_POS_BOTTOM);
  gtk_popover_set_pointing_to (menu, &(GdkRectangle) { x, y, 0, 0 });
}


/* A menu that a finger cannot scroll has to fit in the window */
static void
test_terminal_menu_place (void)
{
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("VteTerminal::window-title-changed", NULL);
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  KgxTerminal *terminal = g_object_new (KGX_TYPE_TERMINAL, "settings", settings, NULL);
  GtkPopover *menu = GTK_POPOVER (vte_terminal_get_context_menu (VTE_TERMINAL (terminal)));
  GtkWidget *window = g_object_new (GTK_TYPE_WINDOW,
                                    "default-width", 780,
                                    "default-height", 310,
                                    "child", terminal,
                                    NULL);
  GdkRectangle rect;
  int width, x, y, before;

  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (window);

  gtk_widget_set_parent (GTK_WIDGET (menu), GTK_WIDGET (terminal));
  gtk_widget_action_set_enabled (GTK_WIDGET (terminal), "term.open-link", TRUE);
  gtk_widget_action_set_enabled (GTK_WIDGET (terminal), "term.copy-link", TRUE);
  gtk_widget_action_set_enabled (GTK_WIDGET (terminal), "term.select-text", TRUE);
  gtk_widget_action_set_enabled (GTK_WIDGET (terminal), "term.show-in-files", TRUE);
  gtk_widget_measure (gtk_popover_get_child (menu), GTK_ORIENTATION_HORIZONTAL, -1,
                      NULL, &width, NULL, NULL);

  /* On its side: next to the finger */
  point_menu (menu, TRUE, 100, 150);
  g_assert_cmpint (gtk_popover_get_position (menu), ==, GTK_POS_RIGHT);
  g_assert_true (gtk_popover_get_has_arrow (menu));

  /* A mouse has a wheel */
  point_menu (menu, FALSE, 100, 150);
  g_assert_cmpint (gtk_popover_get_position (menu), ==, GTK_POS_BOTTOM);

  /* No room next to the finger */
  gtk_window_set_default_size (GTK_WINDOW (window), width * 3 / 2, 310);
  for (int i = 0; i < 100 && gtk_widget_get_width (window) > width * 2; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (window);
  }
  point_menu (menu, TRUE, gtk_widget_get_width (window) / 2, 150);
  g_assert_cmpint (gtk_popover_get_position (menu), ==, GTK_POS_RIGHT);
  g_assert_false (gtk_popover_get_has_arrow (menu));
  g_assert_true (gtk_popover_get_pointing_to (menu, &rect));
  g_assert_cmpint (rect.x + width, <=, gtk_widget_get_width (window));

  /* Upright there is room above or below */
  gtk_window_set_default_size (GTK_WINDOW (window), width * 3 / 2, 700);
  for (int i = 0; i < 100 && gtk_widget_get_height (window) < 680; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (window);
  }
  point_menu (menu, TRUE, 100, 150);
  g_assert_cmpint (gtk_popover_get_position (menu), ==, GTK_POS_TOP);
  g_assert_true (gtk_popover_get_has_arrow (menu));

  /* The keyboard closes below the open menu: place it again */
  gtk_popover_popup (menu);
  kgx_test_flush_widget (window);
  g_assert_true (gtk_widget_get_mapped (GTK_WIDGET (menu)));
  gtk_popover_get_offset (menu, &x, &before);
  y = before;
  gtk_window_set_default_size (GTK_WINDOW (window), width * 3 / 2, 750);
  for (int i = 0; i < 100 && y == before; i++) {
    g_usleep (10000);
    kgx_test_flush_widget (window);
    gtk_popover_get_offset (menu, &x, &y);
  }
  g_assert_cmpint (y, !=, before);
  gtk_popover_popdown (menu);

  gtk_widget_unparent (GTK_WIDGET (menu));
  gtk_window_destroy (GTK_WINDOW (window));
}


static gboolean im_focus;


static void
im_focus_in (GtkIMContext *context)
{
  im_focus = TRUE;
}


static void
im_focus_out (GtkIMContext *context)
{
  im_focus = FALSE;
}


/* A new tab gives its terminal the focus before it shows it. Without the focus of
 * the input method too, the keyboard on the screen does not open for it */
static void
test_terminal_early_focus (void)
{
  G_GNUC_UNUSED g_autoptr (KgxIgnoreDeprecation) ignore =
    kgx_ignore_deprecation_new ("VteTerminal::window-title-changed", NULL);
  g_autoptr (KgxSettings) settings = g_object_new (KGX_TYPE_SETTINGS, NULL);
  GtkIMContextClass *klass = g_type_class_ref (GTK_TYPE_IM_CONTEXT_SIMPLE);
  GtkWidget *terminal = g_object_new (KGX_TYPE_TERMINAL, "settings", settings, NULL);
  GtkWidget *loading = gtk_label_new ("Loading");
  GtkWidget *stack = gtk_stack_new ();
  GtkWidget *window = g_object_new (GTK_TYPE_WINDOW,
                                    "default-width", 360,
                                    "default-height", 300,
                                    "child", stack,
                                    NULL);

  klass->focus_in = im_focus_in;
  klass->focus_out = im_focus_out;

  gtk_stack_add_child (GTK_STACK (stack), loading);
  gtk_stack_add_child (GTK_STACK (stack), terminal);
  gtk_window_present (GTK_WINDOW (window));
  kgx_test_flush_widget (window);
  g_assert_true (gtk_widget_get_mapped (loading));

  /* From here on without a main loop: the window of another test on the same X
   * server may make this one inactive or active at any time, and GTK tells the
   * terminal of both as of a change of the focus */
  gtk_widget_grab_focus (terminal);
  g_assert_true (gtk_widget_is_focus (terminal));
  g_assert_false (gtk_widget_get_realized (terminal));
  g_assert_false (im_focus);

  gtk_stack_set_visible_child (GTK_STACK (stack), terminal);
  g_assert_true (gtk_widget_get_realized (terminal));
  g_assert_true (gtk_widget_is_focus (terminal));
  g_assert_true (im_focus);

  /* To another tab and back */
  gtk_stack_set_visible_child (GTK_STACK (stack), loading);
  gtk_window_set_focus (GTK_WINDOW (window), NULL);
  g_assert_false (im_focus);
  gtk_stack_set_visible_child (GTK_STACK (stack), terminal);
  gtk_widget_grab_focus (terminal);
  g_assert_true (im_focus);

  gtk_window_destroy (GTK_WINDOW (window));
  g_type_class_unref (klass);
}


int
main (int argc, char *argv[])
{
  /* The one that the test counts for */
  g_setenv ("GTK_IM_MODULE", "gtk-im-context-simple", TRUE);

  gtk_test_init (&argc, &argv, NULL);
  adw_init ();

  /* The template looks these up by name */
  g_type_ensure (KGX_TYPE_WINDOW);

  g_test_add_func ("/kgx/terminal/text-at", test_terminal_text_at);
  g_test_add_func ("/kgx/terminal/menu-place", test_terminal_menu_place);
  g_test_add_func ("/kgx/terminal/early-focus", test_terminal_early_focus);

  return g_test_run ();
}
