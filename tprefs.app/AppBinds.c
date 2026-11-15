/* AppBinds.c- application key binds (key combo -> shell command)
 *
 * tprefs - tilemaker Preferences Program
 *
 *  Copyright (c) 1998-2003 Alfredo K. Kojima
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

#include "tprefs.h"

#include <X11/keysym.h>
#include <string.h>

typedef struct _Panel {
	WMBox *box;

	char *sectionName;

	char *description;

	CallbackRec callbacks;

	WMWidget *parent;

	WMLabel *bindsL;
	WMList *bindsLs;

	WMFrame *editF;
	WMLabel *keyL;		/* shows the combo of the selected bind */
	WMTextField *cmdT;	/* command entry */
	WMButton *addB;
	WMButton *updB;
	WMButton *delB;
	WMButton *capB;		/* record a combo for the selected bind */
	WMLabel *instructionsL;

	WMColor *white;
	WMColor *black;
	WMColor *gray;
	WMFont *font;

	Bool capturing;
	char **combos;		/* parallel to list rows */
	char **commands;	/* parallel to list rows */
	int bindCount;
} _Panel;

#define ICON_FILE	"keyboardprefs"

/* ------------------------------- helpers ------------------------------- */

static char *makeRowText(const char *combo, const char *cmd)
{
	char *buf = wmalloc(strlen(combo) + strlen(cmd) + 4);

	sprintf(buf, "%s | %s", combo, cmd);
	return buf;
}

static void setRowText(_Panel *panel, int row)
{
	WMListItem *item;
	char *text;

	text = makeRowText(panel->combos[row], panel->commands[row]);
	item = WMGetListItem(panel->bindsLs, row);
	if (item) {
		if (item->text)
			wfree(item->text);
		item->text = text;
	}
	WMRedisplayWidget(panel->bindsLs);
}

static int findCombo(_Panel *panel, const char *combo, int ignoreRow)
{
	int i;

	for (i = 0; i < panel->bindCount; i++) {
		if (i != ignoreRow && panel->combos[i] && strcmp(panel->combos[i], combo) == 0)
			return i;
	}
	return -1;
}

/* capture a single key combo with the keyboard grabbed */
static char *grabCombo(_Panel *panel)
{
	Display *dpy = WMScreenDisplay(WMWidgetScreen(panel->parent));
	char *shortcut;

	panel->capturing = 1;
	WMSetLabelText(panel->instructionsL,
		       _("Press the desired shortcut key(s) or click the button again to cancel."));
	XGrabKeyboard(dpy, WMWidgetXID(panel->parent), True, GrabModeAsync, GrabModeAsync, CurrentTime);
	shortcut = capture_shortcut(dpy, &panel->capturing, 1);
	XUngrabKeyboard(dpy, CurrentTime);
	panel->capturing = 0;
	WMSetLabelText(panel->instructionsL,
		       _("Click Record to set the shortcut for the selected bind."));

	if (shortcut) {
		char *sp = strchr(shortcut, ' ');

		/* application binds are single key combos */
		if (sp)
			*sp = 0;
	}
	return shortcut;
}

/* ------------------------------ callbacks ------------------------------ */

static void listClick(WMWidget * w, void *data)
{
	_Panel *panel = (_Panel *) data;
	int row = WMGetListSelectedItemRow(w);

	if (row < 0 || row >= panel->bindCount)
		return;

	WMSetLabelText(panel->keyL, panel->combos[row]);
	WMSetTextFieldText(panel->cmdT, panel->commands[row]);
}

static void addBind(WMWidget * w, void *data)
{
	_Panel *panel = (_Panel *) data;
	char *cmd, *combo;
	int row;

	(void) w;

	cmd = WMGetTextFieldText(panel->cmdT);
	if (!cmd || strlen(cmd) == 0) {
		WMRunAlertPanel(WMWidgetScreen(panel->parent), GetWindow(),
				_("Error"), _("Please type a command first."),
				_("OK"), NULL, NULL);
		return;
	}

	combo = grabCombo(panel);
	if (!combo || strlen(combo) == 0) {
		if (combo)
			wfree(combo);
		return;
	}

	if (findCombo(panel, combo, -1) >= 0) {
		char *msg = wstrconcat(_("Shortcut already used by bind: "), combo);

		WMRunAlertPanel(WMWidgetScreen(panel->parent), GetWindow(),
				_("Error"), msg, _("OK"), NULL, NULL);
		wfree(msg);
		wfree(combo);
		return;
	}

	panel->bindCount++;
	panel->combos = wrealloc(panel->combos, panel->bindCount * sizeof(char *));
	panel->commands = wrealloc(panel->commands, panel->bindCount * sizeof(char *));
	panel->combos[panel->bindCount - 1] = combo;
	panel->commands[panel->bindCount - 1] = wstrdup(cmd);

	row = panel->bindCount - 1;
	WMAddListItem(panel->bindsLs, "");
	setRowText(panel, row);
	WMSelectListItem(panel->bindsLs, row);
	listClick(panel->bindsLs, panel);
}

static void updateBind(WMWidget * w, void *data)
{
	_Panel *panel = (_Panel *) data;
	int row = WMGetListSelectedItemRow(panel->bindsLs);
	char *cmd;

	(void) w;

	if (row < 0 || row >= panel->bindCount)
		return;

	cmd = WMGetTextFieldText(panel->cmdT);
	if (!cmd || strlen(cmd) == 0)
		return;

	if (panel->commands[row])
		wfree(panel->commands[row]);
	panel->commands[row] = wstrdup(cmd);
	setRowText(panel, row);
}

static void deleteBind(WMWidget * w, void *data)
{
	_Panel *panel = (_Panel *) data;
	int row = WMGetListSelectedItemRow(panel->bindsLs);
	int i;

	(void) w;

	if (row < 0 || row >= panel->bindCount)
		return;

	wfree(panel->combos[row]);
	wfree(panel->commands[row]);
	for (i = row + 1; i < panel->bindCount; i++) {
		panel->combos[i - 1] = panel->combos[i];
		panel->commands[i - 1] = panel->commands[i];
	}
	panel->bindCount--;
	WMRemoveListItem(panel->bindsLs, row);

	if (panel->bindCount == 0) {
		WMSetLabelText(panel->keyL, NULL);
		WMSetTextFieldText(panel->cmdT, NULL);
	}
}

static void recordBind(WMWidget * w, void *data)
{
	_Panel *panel = (_Panel *) data;
	int row = WMGetListSelectedItemRow(panel->bindsLs);
	char *combo;

	(void) w;

	if (row < 0 || row >= panel->bindCount) {
		WMRunAlertPanel(WMWidgetScreen(panel->parent), GetWindow(),
				_("Error"),
				_("Select a bind in the list before recording a shortcut."),
				_("OK"), NULL, NULL);
		return;
	}

	combo = grabCombo(panel);
	if (!combo || strlen(combo) == 0) {
		if (combo)
			wfree(combo);
		return;
	}

	if (findCombo(panel, combo, row) >= 0) {
		char *msg = wstrconcat(_("Shortcut already used by bind: "), combo);

		WMRunAlertPanel(WMWidgetScreen(panel->parent), GetWindow(),
				_("Error"), msg, _("OK"), NULL, NULL);
		wfree(msg);
		wfree(combo);
		return;
	}

	wfree(panel->combos[row]);
	panel->combos[row] = combo;
	setRowText(panel, row);
	WMSetLabelText(panel->keyL, combo);
}

/* --------------------------- load and save ----------------------------- */

static void showData(_Panel *panel)
{
	WMPropList *array, *item;
	int i, n;

	array = GetObjectForKey("AppBinds");
	if (!array || !WMIsPLArray(array))
		return;

	n = WMGetPropListItemCount(array);
	for (i = 0; i < n; i++) {
		const char *val, *sep;
		char combo[64];
		size_t len;

		item = WMGetFromPLArray(array, i);
		if (!item || !WMIsPLString(item))
			continue;

		val = WMGetFromPLString(item);
		sep = strstr(val, " | ");
		if (!sep)
			continue;

		len = (size_t) (sep - val);
		if (len == 0 || len >= sizeof(combo))
			continue;
		memcpy(combo, val, len);
		combo[len] = 0;
		if (sep[3] == 0)
			continue;

		panel->bindCount++;
		panel->combos = wrealloc(panel->combos, panel->bindCount * sizeof(char *));
		panel->commands = wrealloc(panel->commands, panel->bindCount * sizeof(char *));
		panel->combos[panel->bindCount - 1] = wstrdup(combo);
		panel->commands[panel->bindCount - 1] = wstrdup(sep + 3);
		WMAddListItem(panel->bindsLs, "");
		setRowText(panel, panel->bindCount - 1);
	}
}

static void storeData(_Panel *panel)
{
	WMPropList *array;
	int i;

	if (panel->bindCount == 0) {
		RemoveObjectForKey("AppBinds");
		return;
	}

	array = WMCreatePLArray(NULL);
	for (i = 0; i < panel->bindCount; i++) {
		char *val = makeRowText(panel->combos[i], panel->commands[i]);
		WMPropList *entry = WMCreatePLString(val);

		WMAddToPLArray(array, entry);
		WMReleasePropList(entry);
		wfree(val);
	}
	SetObjectForKey(array, "AppBinds");
	WMReleasePropList(array);
}

/* ------------------------------- panel --------------------------------- */

static void createPanel(Panel * p)
{
	_Panel *panel = (_Panel *) p;
	WMScreen *scr = WMWidgetScreen(panel->parent);
	WMColor *color;
	WMFont *boldFont;

	panel->capturing = 0;
	panel->combos = NULL;
	panel->commands = NULL;
	panel->bindCount = 0;

	panel->white = WMWhiteColor(scr);
	panel->black = WMBlackColor(scr);
	panel->gray = WMGrayColor(scr);
	panel->font = WMSystemFontOfSize(scr, 12);

	panel->box = WMCreateBox(panel->parent);
	WMSetViewExpandsToParent(WMWidgetView(panel->box), 2, 2, 2, 2);

	boldFont = WMBoldSystemFontOfSize(scr, 12);

	/* **************** Binds list **************** */
	panel->bindsL = WMCreateLabel(panel->box);
	WMResizeWidget(panel->bindsL, 314, 20);
	WMMoveWidget(panel->bindsL, 9, 9);
	WMSetLabelFont(panel->bindsL, boldFont);
	WMSetLabelText(panel->bindsL, _("Application Binds"));
	WMSetLabelRelief(panel->bindsL, WRSunken);
	WMSetLabelTextAlignment(panel->bindsL, WACenter);
	color = WMDarkGrayColor(scr);
	WMSetWidgetBackgroundColor(panel->bindsL, color);
	WMReleaseColor(color);
	WMSetLabelTextColor(panel->bindsL, panel->white);

	panel->bindsLs = WMCreateList(panel->box);
	WMResizeWidget(panel->bindsLs, 314, 222);
	WMMoveWidget(panel->bindsLs, 9, 31);
	WMSetListAction(panel->bindsLs, listClick, panel);

	/* **************** Edit side **************** */
	panel->editF = WMCreateFrame(panel->box);
	WMResizeWidget(panel->editF, 178, 222);
	WMMoveWidget(panel->editF, 333, 8);
	WMSetFrameTitle(panel->editF, _("Bind"));

	panel->cmdT = WMCreateTextField(panel->editF);
	WMResizeWidget(panel->cmdT, 160, 20);
	WMMoveWidget(panel->cmdT, 9, 24);

	panel->keyL = WMCreateLabel(panel->editF);
	WMResizeWidget(panel->keyL, 160, 20);
	WMMoveWidget(panel->keyL, 9, 54);
	WMSetLabelRelief(panel->keyL, WRSunken);
	WMSetLabelTextAlignment(panel->keyL, WACenter);

	panel->addB = WMCreateCommandButton(panel->editF);
	WMResizeWidget(panel->addB, 75, 24);
	WMMoveWidget(panel->addB, 9, 84);
	WMSetButtonText(panel->addB, _("Add"));
	WMSetButtonAction(panel->addB, addBind, panel);

	panel->updB = WMCreateCommandButton(panel->editF);
	WMResizeWidget(panel->updB, 75, 24);
	WMMoveWidget(panel->updB, 94, 84);
	WMSetButtonText(panel->updB, _("Update"));
	WMSetButtonAction(panel->updB, updateBind, panel);

	panel->delB = WMCreateCommandButton(panel->editF);
	WMResizeWidget(panel->delB, 75, 24);
	WMMoveWidget(panel->delB, 9, 114);
	WMSetButtonText(panel->delB, _("Delete"));
	WMSetButtonAction(panel->delB, deleteBind, panel);

	panel->capB = WMCreateCommandButton(panel->editF);
	WMResizeWidget(panel->capB, 75, 24);
	WMMoveWidget(panel->capB, 94, 114);
	WMSetButtonText(panel->capB, _("Record"));
	WMSetButtonAction(panel->capB, recordBind, panel);

	panel->instructionsL = WMCreateLabel(panel->editF);
	WMResizeWidget(panel->instructionsL, 160, 66);
	WMMoveWidget(panel->instructionsL, 9, 148);
	WMSetLabelTextAlignment(panel->instructionsL, WACenter);
	WMSetLabelWraps(panel->instructionsL, True);
	WMSetLabelText(panel->instructionsL,
		       _("Type a command, click Add and press the shortcut. "
			 "Record changes the shortcut of a selected bind."));

	WMMapSubwidgets(panel->editF);

	WMReleaseFont(boldFont);

	WMRealizeWidget(panel->box);
	WMMapSubwidgets(panel->box);

	showData(panel);
}

Panel *InitAppBinds(WMWidget *parent)
{
	_Panel *panel;

	panel = wmalloc(sizeof(_Panel));

	panel->sectionName = _("Application Binds");

	panel->description = _("Run applications and commands with your own\n"
			       "key shortcuts, set the same way as in a game.");

	panel->parent = parent;

	panel->callbacks.createWidgets = createPanel;
	panel->callbacks.updateDomain = storeData;

	AddSection(panel, ICON_FILE);

	return panel;
}
