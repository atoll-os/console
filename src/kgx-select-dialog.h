/* kgx-select-dialog.h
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

#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

#define KGX_TYPE_SELECT_DIALOG (kgx_select_dialog_get_type ())

G_DECLARE_FINAL_TYPE (KgxSelectDialog, kgx_select_dialog, KGX, SELECT_DIALOG, AdwDialog)

AdwDialog *kgx_select_dialog_new (const char                 *text,
                                  int                         offset,
                                  const PangoFontDescription *font,
                                  double                      font_scale);

G_END_DECLS
