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


int
main (int argc, char *argv[])
{
  gtk_test_init (&argc, &argv, NULL);
  adw_init ();

  /* The template looks these up by name */
  g_type_ensure (KGX_TYPE_WINDOW);

  g_test_add_func ("/kgx/terminal/text-at", test_terminal_text_at);

  return g_test_run ();
}
