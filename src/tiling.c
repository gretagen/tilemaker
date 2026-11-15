/* tiling.c - tiling integration for the tilemaker tiling window manager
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

#include "wconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>

#include "WindowMaker.h"
#include "tiling.h"
#include "window.h"
#include "screen.h"
#include "workspace.h"
#include "framewin.h"
#include "xinerama.h"
#include "stacking.h"
#include "wmspec.h"

/* layout tuning; later exposed through tprefs */
#define TILE_GAP_INNER	6
#define TILE_GAP_OUTER	6

/*
 * Storage: every workspace has one dwindle root per head, kept in the
 * WWorkspace structure (tile_roots). Roots are created lazily.
 */
static WTileNode **root_slot(WScreen *scr, int workspace, int head)
{
    WWorkspace *wspace;
    WTileNode **grown;
    int new_count;

    if (workspace < 0 || workspace >= scr->workspace_count)
        return NULL;

    wspace = scr->workspaces[workspace];
    if (head < 0)
        head = 0;

    if (head >= wspace->tile_root_count) {
        new_count = wXineramaHeads(scr);
        if (new_count <= head)
            new_count = head + 1;

        grown = realloc(wspace->tile_roots, new_count * sizeof(WTileNode *));
        if (!grown)
            return NULL;

        memset(grown + wspace->tile_root_count, 0,
               (new_count - wspace->tile_root_count) * sizeof(WTileNode *));
        wspace->tile_roots = grown;
        wspace->tile_root_count = new_count;
    }

    return &wspace->tile_roots[head];
}

Bool wTileShouldTile(WWindow *wwin)
{
    if (!wwin || !wwin->frame || !wwin->frame->core)
        return False;

    if (wwin->flags.is_dockapp || wwin->flags.internal_window)
        return False;

    /* sticky windows behave like panels: keep them floating */
    if (IS_OMNIPRESENT(wwin))
        return False;

    if (WFLAGP(wwin, floating) || WFLAGP(wwin, sunken))
        return False;

    /* dialogs and other transients float over the layout */
    if (wwin->transient_for != None && wwin->transient_for != wwin->screen_ptr->root_win)
        return False;

    /* desktop/dock/toolbar/splash/... windows keep their own geometry */
    if (wNETWMTypeIsFloating(wwin))
        return False;

    return True;
}

Bool wTileIsTiled(WWindow *wwin)
{
    return wwin && wwin->flags.tiled;
}

/* detach a window from whatever tree it lives in (searches all
 * workspaces so stale membership can never leak) */
static Bool detach_window(WWindow *wwin)
{
    WScreen *scr = wwin->screen_ptr;
    int ws, head;
    Bool removed = False;

    for (ws = 0; ws < scr->workspace_count; ws++) {
        WWorkspace *wspace = scr->workspaces[ws];

        for (head = 0; head < wspace->tile_root_count; head++) {
            if (wspace->tile_roots[head] &&
                wDwindleRemove(&wspace->tile_roots[head], wwin))
                removed = True;
        }
    }

    return removed;
}

static void attach_window(WWindow *wwin)
{
    WScreen *scr = wwin->screen_ptr;
    WTileNode **slot;
    WWindow *neighbor = NULL;
    int ws, head;

    if (wwin->flags.tiled)
        return;

    ws = wwin->frame->workspace;
    head = wGetHeadForWindow(wwin);

    slot = root_slot(scr, ws, head);
    if (!slot)
        return;

    /* split around the focused window when it lives on the same
     * workspace, otherwise the first leaf of the tree */
    if (scr->focused_window && scr->focused_window != wwin &&
        scr->focused_window->frame->workspace == ws)
        neighbor = scr->focused_window;

    wDwindleInsert(slot, wwin, neighbor);
    wwin->flags.tiled = 1;
}

/* apply a leaf's assigned rectangle to its window */
static void apply_leaf(WTileNode *node, WScreen *scr)
{
    WWindow *wwin = node->wwin;
    int adj, cw, ch;

    if (!wwin || !wwin->frame)
        return;

    /* windows with special geometry keep it; they still hold their
     * slot in the layout */
    if (wwin->flags.maximized || wwin->flags.fullscreen || wwin->flags.shaded)
        return;

    if (wwin->frame->workspace != scr->current_workspace)
        return;

    if (wwin->flags.miniaturized || wwin->flags.hidden)
        return;

    adj = HAS_BORDER(wwin) ? scr->frame_border_width * 2 : 0;

    /* node rectangle is for the whole frame: subtract border and the
     * titlebar/resizebar to get the client size (same arithmetic as
     * wMaximizeWindow) */
    cw = (int)node->width - adj;
    ch = (int)node->height - adj - wwin->frame->top_width - wwin->frame->bottom_width;

    if (cw < 1)
        cw = 1;
    if (ch < 1)
        ch = 1;

    /* deliberately no size-hint constraint: the layout owns geometry */
    wWindowConfigure(wwin, node->x, node->y, cw, ch);
}

static void apply_tree(WTileNode *node, WScreen *scr)
{
    if (!node)
        return;

    if (!node->first) {
        apply_leaf(node, scr);
        return;
    }

    apply_tree(node->first, scr);
    apply_tree(node->second, scr);
}

void wTileArrange(WScreen *scr, int workspace)
{
    int head, heads;

    if (!scr)
        return;

    /* only the visible workspace ever gets geometry applied;
     * the rest is arranged when it becomes current */
    if (workspace != scr->current_workspace)
        return;

    heads = wXineramaHeads(scr);

    for (head = 0; head < heads; head++) {
        WTileNode **slot = root_slot(scr, workspace, head);
        WArea usable;
        int x, y, w, h, gap;

        if (!slot || !*slot)
            continue;

        /* usable area already excludes dock/icon space when the
         * no_window_over_dock preference is set */
        usable = wGetUsableAreaForHead(scr, head, NULL, True);

        gap = TILE_GAP_OUTER;
        x = usable.x1 + gap;
        y = usable.y1 + gap;
        w = usable.x2 - usable.x1 - 2 * gap;
        h = usable.y2 - usable.y1 - 2 * gap;

        if (w < 64) {
            x = usable.x1;
            w = usable.x2 - usable.x1;
        }
        if (h < 64) {
            y = usable.y1;
            h = usable.y2 - usable.y1;
        }

        wDwindleLayout(*slot, x, y, (unsigned int)w, (unsigned int)h, TILE_GAP_INNER);
        apply_tree(*slot, scr);
    }
}

void wTileArrangeAll(WScreen *scr)
{
    if (scr)
        wTileArrange(scr, scr->current_workspace);
}

void wTileManageWindow(WWindow *wwin)
{
    WScreen *scr = wwin->screen_ptr;

    if (wwin->flags.miniaturized || wwin->flags.hidden)
        return;

    if (wTileShouldTile(wwin)) {
        attach_window(wwin);
        wTileArrange(scr, wwin->frame->workspace);
    } else if (!wwin->flags.is_dockapp && !IS_OMNIPRESENT(wwin) &&
               !WFLAGP(wwin, floating) && !WFLAGP(wwin, sunken) &&
               (wwin->transient_for != None || wNETWMTypeIsFloating(wwin))) {
        /* dialogs and typed windows float above the tiles */
        ChangeStackingLevel(wwin->frame->core, WMFloatingLevel);
    }
}

void wTileUnmanageWindow(WWindow *wwin)
{
    WScreen *scr = wwin->screen_ptr;

    if (!wwin->flags.tiled)
        return;

    detach_window(wwin);
    wwin->flags.tiled = 0;
    wTileArrangeAll(scr);
}

void wTileSuspendWindow(WWindow *wwin)
{
    WScreen *scr = wwin->screen_ptr;

    if (!wwin->flags.tiled)
        return;

    detach_window(wwin);
    wwin->flags.tiled = 0;
    wTileArrangeAll(scr);
}

void wTileResumeWindow(WWindow *wwin)
{
    WScreen *scr = wwin->screen_ptr;

    if (wwin->flags.tiled)
        return;

    if (wwin->flags.miniaturized || wwin->flags.hidden || wwin->flags.destroyed)
        return;

    /* user-floated windows stay out of the layout */
    if (wwin->flags.floating)
        return;

    if (!wTileShouldTile(wwin))
        return;

    attach_window(wwin);
    wTileArrange(scr, wwin->frame->workspace);
}

void wTileWorkspaceChanged(WWindow *wwin, int old_workspace)
{
    WScreen *scr = wwin->screen_ptr;

    (void) old_workspace;

    if (!wwin->flags.tiled)
        return;

    detach_window(wwin);

    if (wwin->flags.miniaturized || wwin->flags.hidden) {
        /* not visible anywhere; re-attach on deiconify/unhide */
        wwin->flags.tiled = 0;
        return;
    }

    /* stays tiled, just lives in the other workspace's tree now */
    attach_window(wwin);
    wTileArrangeAll(scr);
}

void wTileForgetWorkspace(WScreen *scr, int workspace)
{
    WWorkspace *wspace;
    int head;

    if (workspace < 0 || workspace >= scr->workspace_count)
        return;

    wspace = scr->workspaces[workspace];
    if (!wspace->tile_roots)
        return;

    for (head = 0; head < wspace->tile_root_count; head++)
        wDwindleFreeTree(wspace->tile_roots[head]);

    wfree(wspace->tile_roots);
    wspace->tile_roots = NULL;
    wspace->tile_root_count = 0;
}

void wTileSetFloating(WWindow *wwin, Bool floating)
{
    WScreen *scr = wwin->screen_ptr;

    if (floating) {
        if (!wwin->flags.tiled)
            return;

        detach_window(wwin);
        wwin->flags.tiled = 0;
        wwin->flags.floating = 1;

        ChangeStackingLevel(wwin->frame->core, WMFloatingLevel);
        wTileArrangeAll(scr);
    } else {
        if (wwin->flags.floating)
            wwin->flags.floating = 0;

        if (wwin->flags.tiled)
            return;

        if (wwin->flags.miniaturized || wwin->flags.hidden || wwin->flags.destroyed)
            return;

        if (!wTileShouldTile(wwin))
            return;

        ChangeStackingLevel(wwin->frame->core,
                            WFLAGP(wwin, sunken) ? WMSunkenLevel : WMNormalLevel);
        attach_window(wwin);
        wTileArrange(scr, wwin->frame->workspace);
    }
}

void wTileSwapDirection(WWindow *wwin, WSwapDir dir)
{
    WScreen *scr;
    WTileNode **slot;
    int ws, head;

    if (!wwin || !wwin->frame || !wwin->flags.tiled)
        return;

    scr = wwin->screen_ptr;
    ws = wwin->frame->workspace;

    /* only the visible layout has applied geometry */
    if (ws != scr->current_workspace)
        return;

    head = wGetHeadForWindow(wwin);
    slot = root_slot(scr, ws, head);
    if (!slot || !*slot)
        return;

    if (wDwindleSwap(*slot, wwin, dir))
        wTileArrange(scr, ws);
}
