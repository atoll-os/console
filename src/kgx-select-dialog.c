/* kgx-select-dialog.c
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

#include "kgx-utils.h"

#include "kgx-select-dialog.h"


/**
 * KgxSelectDialog:
 *
 * The text of a terminal, to select a part of it by touch
 *
 * A finger that moves over the terminal scrolls it, and VTE has neither
 * selection handles nor a way to set the selection. #GtkTextView has them.
 */
struct _KgxSelectDialog {
  AdwDialog      parent;

  GtkWidget     *text_view;
  GtkTextBuffer *buffer;
};


G_DEFINE_FINAL_TYPE (KgxSelectDialog, kgx_select_dialog, ADW_TYPE_DIALOG)


static void
copy_activated (GtkWidget  *widget,
                const char *action_name,
                GVariant   *parameter)
{
  KgxSelectDialog *self = KGX_SELECT_DIALOG (widget);
  g_autofree char *text = NULL;
  GtkTextIter start, end;

  if (!gtk_text_buffer_get_selection_bounds (self->buffer, &start, &end)) {
    return;
  }

  text = gtk_text_buffer_get_text (self->buffer, &start, &end, FALSE);
  gdk_clipboard_set_text (gtk_widget_get_clipboard (widget), text);

  adw_dialog_close (ADW_DIALOG (self));
}


static void
select_all_activated (GtkWidget  *widget,
                      const char *action_name,
                      GVariant   *parameter)
{
  KgxSelectDialog *self = KGX_SELECT_DIALOG (widget);
  GtkTextIter start, end;

  gtk_text_buffer_get_bounds (self->buffer, &start, &end);
  gtk_text_buffer_select_range (self->buffer, &start, &end);
}


static void
has_selection_changed (KgxSelectDialog *self)
{
  gtk_widget_action_set_enabled (GTK_WIDGET (self),
                                 "select.copy",
                                 gtk_text_buffer_get_has_selection (self->buffer));
}


static void
select_word_at (KgxSelectDialog *self, int offset)
{
  GtkTextIter start, end;

  gtk_text_buffer_get_iter_at_offset (self->buffer, &start, offset);
  end = start;

  /* Words as a shell has them: a path, an option or an address is one */
  while (!gtk_text_iter_starts_line (&start)) {
    GtkTextIter previous = start;

    gtk_text_iter_backward_char (&previous);
    if (g_unichar_isspace (gtk_text_iter_get_char (&previous))) {
      break;
    }
    start = previous;
  }

  while (!gtk_text_iter_ends_line (&end) &&
         !g_unichar_isspace (gtk_text_iter_get_char (&end))) {
    gtk_text_iter_forward_char (&end);
  }

  gtk_text_buffer_select_range (self->buffer, &start, &end);
}


static void
long_pressed (KgxSelectDialog *self,
              double           x,
              double           y,
              GtkGesture      *gesture)
{
  GtkTextIter iter;
  int buffer_x, buffer_y;

  /* #GtkTextView has a double tap only, and drops the selection when a
   * finger is lifted, unless something else has claimed the touch */
  gtk_gesture_set_state (gesture, GTK_EVENT_SEQUENCE_CLAIMED);

  gtk_text_view_window_to_buffer_coords (GTK_TEXT_VIEW (self->text_view),
                                         GTK_TEXT_WINDOW_WIDGET,
                                         x, y,
                                         &buffer_x, &buffer_y);
  gtk_text_view_get_iter_at_location (GTK_TEXT_VIEW (self->text_view),
                                      &iter,
                                      buffer_x, buffer_y);

  select_word_at (self, gtk_text_iter_get_offset (&iter));
}


static void
kgx_select_dialog_map (GtkWidget *widget)
{
  KgxSelectDialog *self = KGX_SELECT_DIALOG (widget);

  GTK_WIDGET_CLASS (kgx_select_dialog_parent_class)->map (widget);

  gtk_text_view_scroll_to_mark (GTK_TEXT_VIEW (self->text_view),
                                gtk_text_buffer_get_insert (self->buffer),
                                0.0, TRUE, 0.0, 0.5);
}


static void
kgx_select_dialog_class_init (KgxSelectDialogClass *klass)
{
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  widget_class->map = kgx_select_dialog_map;

  gtk_widget_class_set_template_from_resource (widget_class,
                                               KGX_APPLICATION_PATH "kgx-select-dialog.ui");

  gtk_widget_class_bind_template_child (widget_class, KgxSelectDialog, text_view);
  gtk_widget_class_bind_template_child (widget_class, KgxSelectDialog, buffer);

  gtk_widget_class_bind_template_callback (widget_class, has_selection_changed);
  gtk_widget_class_bind_template_callback (widget_class, long_pressed);

  gtk_widget_class_install_action (widget_class, "select.copy", NULL, copy_activated);
  gtk_widget_class_install_action (widget_class, "select.all", NULL, select_all_activated);
}


static void
kgx_select_dialog_init (KgxSelectDialog *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));

  has_selection_changed (self);
}


/**
 * kgx_select_dialog_new:
 * @text: the text to select from
 * @offset: where in @text (in characters) the word is that is selected first
 * @font: the font of the terminal
 * @font_scale: the scale of @font
 *
 * Returns: (transfer floating): the new #KgxSelectDialog
 */
AdwDialog *
kgx_select_dialog_new (const char                 *text,
                       int                         offset,
                       const PangoFontDescription *font,
                       double                      font_scale)
{
  KgxSelectDialog *self = g_object_new (KGX_TYPE_SELECT_DIALOG, NULL);
  GtkTextIter start, end;
  GtkTextTag *tag;

  gtk_text_buffer_set_text (self->buffer, text, -1);

  /* Lines break where they are full, as in the terminal */
  tag = gtk_text_buffer_create_tag (self->buffer, NULL,
                                    "insert-hyphens", FALSE,
                                    "scale", font_scale,
                                    NULL);
  if (font) {
    g_object_set (tag, "font-desc", font, NULL);
  }
  gtk_text_buffer_get_bounds (self->buffer, &start, &end);
  gtk_text_buffer_apply_tag (self->buffer, tag, &start, &end);

  select_word_at (self, offset);

  return ADW_DIALOG (self);
}
