/* dwindle.h - dwindle layout tree for the tilemaker tiling window manager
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

#ifndef WMDWINDLE_H_
#define WMDWINDLE_H_

#include <X11/Xlib.h>

/*
 * Dwindle layout: a binary tree. Internal nodes split their rectangle
 * between two children, leaves hold one window each. On insert, the
 * target leaf is split in two; the direction is derived from the leaf's
 * aspect ratio (wide -> side by side, tall -> stacked), which produces
 * the recursive dwindle pattern used by hyprland/mangowm.
 */

typedef enum {
    WT_ROW_SPLIT = 0,		/* children stacked one above the other */
    WT_COL_SPLIT = 1		/* children side by side */
} WTSplitDir;

typedef struct WTileNode {
    struct WTileNode *parent;

    /* rectangle assigned by the last layout pass (screen coordinates) */
    int x, y;
    unsigned int width, height;

    /* split data for internal nodes */
    WTSplitDir dir;
    float ratio;		/* fraction of the space given to ->first */
    struct WTileNode *first;
    struct WTileNode *second;

    /* leaf data: exactly one of these is set on a leaf */
    struct WWindow *wwin;
} WTileNode;

/* find the leaf holding the given window (NULL if not in the tree) */
WTileNode *wDwindleLeafForWindow(struct WWindow *wwin, WTileNode *root);

/* insert a window; splits the leaf holding 'neighbor' (or the first
 * leaf when neighbor is NULL or not part of this tree) */
void wDwindleInsert(WTileNode **root, struct WWindow *wwin, struct WWindow *neighbor);

/* remove the window from the tree, collapsing its ancestors.
 * Returns True when the window was found and removed. */
Bool wDwindleRemove(WTileNode **root, struct WWindow *wwin);

/* free the whole tree */
void wDwindleFreeTree(WTileNode *root);

/* directions for wDwindleSwap() */
typedef enum {
	WT_SWAP_LEFT,
	WT_SWAP_RIGHT,
	WT_SWAP_UP,
	WT_SWAP_DOWN
} WSwapDir;

/*
 * Swap the window at 'wwin' with the nearest leaf in the given
 * direction (i3/hyprland-style window movement in the layout).
 * Neighbors must overlap the target on the perpendicular axis; the
 * closest center wins. Returns True when a swap happened.
 */
Bool wDwindleSwap(WTileNode *root, struct WWindow *wwin, WSwapDir dir);

/* assign rectangles to every node; 'gap' is applied between split
 * children (the caller pre-shrinks the region for the outer gap) */
void wDwindleLayout(WTileNode *root, int x, int y, unsigned int width,
                    unsigned int height, int gap);

#endif /* WMDWINDLE_H_ */
