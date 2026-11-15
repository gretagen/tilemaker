/* tiling.h - tiling integration for the tilemaker tiling window manager
 *
 *  Window Maker window manager
 *
 *  Copyright (c) 1997-2003 Alfredo K. Kojima
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, see <https://www.gnu.org/licenses/>.
 */

#ifndef WM_TILING_H_
#define WM_TILING_H_

#include "dwindle.h"

struct WWindow;
struct _WScreen;

/* should this window participate in the tiling layout?
 * (normal, non-transient, non-floating, non-dockapp, ...) */
Bool wTileShouldTile(struct WWindow *wwin);

/* is the window currently part of a layout tree? */
Bool wTileIsTiled(struct WWindow *wwin);

/* manage-time hook: attach the window to its workspace tree and
 * arrange, so it maps directly into its tile */
void wTileManageWindow(struct WWindow *wwin);

/* unmanage-time hook: window is gone for good; free its slot */
void wTileUnmanageWindow(struct WWindow *wwin);

/* iconify/hide: window stays managed but leaves the layout */
void wTileSuspendWindow(struct WWindow *wwin);

/* deiconify/unhide: window re-enters the layout */
void wTileResumeWindow(struct WWindow *wwin);

/* window moved to another workspace: move its slot along */
void wTileWorkspaceChanged(struct WWindow *wwin, int old_workspace);

/* workspace is being deleted: free its layout trees */
void wTileForgetWorkspace(struct _WScreen *scr, int workspace);

/* (re)compute and apply the layout of one workspace; only the
 * current workspace is ever applied, the rest is done on switch */
void wTileArrange(struct _WScreen *scr, int workspace);

/* re-apply the layout of the current workspace (screen/dock changes) */
void wTileArrangeAll(struct _WScreen *scr);

/* runtime float toggle: take the window out of (or put it back
 * into) the layout */
void wTileSetFloating(struct WWindow *wwin, Bool floating);

/* directional swap: exchange the window's tile with the nearest
 * neighbor left/right/up/down in the dwindle layout (i3-style
 * window movement). No-op for floating windows. */
void wTileSwapDirection(struct WWindow *wwin, WSwapDir dir);

#endif /* WM_TILING_H_ */
