/* test-select-dialog.c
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

#include "kgx-application.h"
#include "kgx-locale.h"
#include "kgx-test-gtk-utils.h"
#include "kgx-test-utils.h"

#include "kgx-select-dialog.h"


static void
got_text (GObject *source, GAsyncResult *res, gpointer user_data)
{
  g_autoptr (GError) error = NULL;
  char **text = user_data;

  *text = gdk_clipboard_read_text_finish (GDK_CLIPBOARD (source), res, &error);
  g_assert_no_error (error);
}


static void
assert_copies (const char *text, int offset, gboolean all, const char *expected)
{
  GtkWidget *window = g_object_new (GTK_TYPE_WINDOW,
                                    "default-width", 360,
                                    "default-height", 600,
                                    NULL);
  AdwDialog *dialog = kgx_select_dialog_new (text, offset, NULL, 1.0);
  g_autofree char *copied = NULL;

  gtk_window_present (GTK_WINDOW (window));
  adw_dialog_present (dialog, window);
  kgx_test_flush_widget (window);

  if (all) {
    gtk_widget_activate_action (GTK_WIDGET (dialog), "select.all", NULL);
  }
  gtk_widget_activate_action (GTK_WIDGET (dialog), "select.copy", NULL);

  gdk_clipboard_read_text_async (gtk_widget_get_clipboard (window), NULL, got_text, &copied);
  while (!copied) {
    g_main_context_iteration (NULL, TRUE);
  }

  g_assert_cmpstr (copied, ==, expected);

  gtk_window_destroy (GTK_WINDOW (window));
}


static void
test_select_dialog_word (void)
{
  const char *text = "$ ls -l /srv/übung/a-b.txt\nnext line";

  /* In the middle, at both ends, after a character of two bytes */
  assert_copies (text, 17, FALSE, "/srv/übung/a-b.txt");
  assert_copies (text, 8, FALSE, "/srv/übung/a-b.txt");
  assert_copies (text, 26, FALSE, "/srv/übung/a-b.txt");
  assert_copies (text, 6, FALSE, "-l");
  assert_copies (text, 28, FALSE, "next");
}


static void
test_select_dialog_all (void)
{
  assert_copies ("one\ntwo", 0, TRUE, "one\ntwo");
}


static GtkEventController *
find_long_press (GtkWidget *widget)
{
  g_autoptr (GListModel) controllers = gtk_widget_observe_controllers (widget);

  for (guint i = 0; i < g_list_model_get_n_items (controllers); i++) {
    g_autoptr (GtkEventController) controller = g_list_model_get_item (controllers, i);

    if (GTK_IS_GESTURE_LONG_PRESS (controller)) {
      return controller;
    }
  }

  return NULL;
}


static void
test_select_dialog_long_press (void)
{
  GtkWidget *window = g_object_new (GTK_TYPE_WINDOW,
                                    "default-width", 360,
                                    "default-height", 600,
                                    NULL);
  AdwDialog *dialog = kgx_select_dialog_new ("first\nsome /other/word here", 0, NULL, 1.0);
  GtkTextView *view;
  GtkTextBuffer *buffer;
  GtkEventController *long_press;
  GtkTextIter iter, start, end;
  GdkRectangle at;
  g_autofree char *selected = NULL;
  int x, y;

  gtk_window_present (GTK_WINDOW (window));
  adw_dialog_present (dialog, window);
  kgx_test_flush_widget (window);

  view = GTK_TEXT_VIEW (gtk_widget_get_template_child (GTK_WIDGET (dialog),
                                                       KGX_TYPE_SELECT_DIALOG,
                                                       "text_view"));
  buffer = gtk_text_view_get_buffer (view);
  long_press = find_long_press (GTK_WIDGET (view));
  g_assert_nonnull (long_press);

  gtk_text_buffer_get_iter_at_line_offset (buffer, &iter, 1, 8);
  gtk_text_view_get_iter_location (view, &iter, &at);
  gtk_text_view_buffer_to_window_coords (view, GTK_TEXT_WINDOW_WIDGET,
                                         at.x + 1, at.y + at.height / 2,
                                         &x, &y);
  g_signal_emit_by_name (long_press, "pressed", (double) x, (double) y);

  g_assert_true (gtk_text_buffer_get_selection_bounds (buffer, &start, &end));
  selected = gtk_text_buffer_get_text (buffer, &start, &end, FALSE);
  g_assert_cmpstr (selected, ==, "/other/word");

  gtk_window_destroy (GTK_WINDOW (window));
}


int
main (int argc, char *argv[])
{
  gtk_test_init (&argc, &argv, NULL);
  adw_init ();

  g_test_add_func ("/kgx/select-dialog/word", test_select_dialog_word);
  g_test_add_func ("/kgx/select-dialog/all", test_select_dialog_all);
  g_test_add_func ("/kgx/select-dialog/long-press", test_select_dialog_long_press);

  return g_test_run ();
}
