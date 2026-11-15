/* tprefs.c- main window and other basic stuff
 *
 *  tprefs - tilemaker Preferences Program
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

#include "config.h"

#include "tprefs.h"
#include <assert.h>
#include <X11/Xatom.h>

#ifdef HAVE_STDNORETURN
#include <stdnoreturn.h>
#endif


#define MAX_SECTIONS 32

typedef struct _tprefs {
	WMWindow *win;

	WMScrollView *scrollV;
	WMFrame *buttonF;
	WMButton *sectionB[MAX_SECTIONS];

	int sectionCount;

	WMButton *saveBtn;
	WMButton *closeBtn;
	WMButton *undoBtn;
	WMButton *undosBtn;

	WMButton *balloonBtn;

	WMFrame *banner;
	WMLabel *nameL;
	WMLabel *versionL;
	WMLabel *statusL;

	Panel *currentPanel;
} _tprefs;

static _tprefs tprefs;

/* system wide defaults dictionary. Read-only */
static WMPropList *GlobalDB = NULL;
/* user defaults dictionary */
static WMPropList *TilemakerDB = NULL;
static char *TilemakerDBPath = NULL;

static Bool TIFFOK = False;

#define INITIALIZED_PANEL	(1<<0)

static void loadConfigurations(WMScreen * scr, WMWindow * mainw);

static void savePanelData(Panel * panel);

static void prepareForClose(void);

static noreturn void quit(WMWidget *w, void *data)
{
	/* Parameter not used, but tell the compiler that it is ok */
	(void) w;
	(void) data;

	prepareForClose();

	WMReleaseApplication();
	exit(0);
}

static void save(WMWidget * w, void *data)
{
	int i;
	WMPropList *p1, *p2;
	WMPropList *keyList;
	WMPropList *key;
	XEvent ev;

	/* Parameter not used, but tell the compiler that it is ok */
	(void) data;

	/*    puts("gathering data"); */
	for (i = 0; i < tprefs.sectionCount; i++) {
		PanelRec *rec = WMGetHangedData(tprefs.sectionB[i]);
		if ((rec->callbacks.flags & INITIALIZED_PANEL))
			savePanelData((Panel *) rec);
	}
	/*    puts("compressing data"); */
	/* compare the user dictionary with the global and remove redundant data */
	keyList = WMGetPLDictionaryKeys(GlobalDB);
	/*    puts(WMGetPropListDescription(TilemakerDB, False)); */
	for (i = 0; i < WMGetPropListItemCount(keyList); i++) {
		key = WMGetFromPLArray(keyList, i);

		/* We don't have this value anyway, so no problem.
		 * Probably  a new option */
		p1 = WMGetFromPLDictionary(TilemakerDB, key);
		if (!p1)
			continue;
		/* The global doesn't have it, so no problem either. */
		p2 = WMGetFromPLDictionary(GlobalDB, key);
		if (!p2)
			continue;
		/* If both values are the same, don't save. */
		if (WMIsPropListEqualTo(p1, p2))
			WMRemoveFromPLDictionary(TilemakerDB, key);
	}
	/*    puts(WMGetPropListDescription(TilemakerDB, False)); */
	WMReleasePropList(keyList);
	/*    puts("storing data"); */

	WMWritePropListToFile(TilemakerDB, TilemakerDBPath);

	memset(&ev, 0, sizeof(XEvent));

	ev.xclient.type = ClientMessage;
	ev.xclient.message_type = XInternAtom(WMScreenDisplay(WMWidgetScreen(w)), "_WINDOWMAKER_COMMAND", False);
	ev.xclient.window = DefaultRootWindow(WMScreenDisplay(WMWidgetScreen(w)));
	ev.xclient.format = 8;
	strncpy(ev.xclient.data.b, "Reconfigure", sizeof(ev.xclient.data.b));

	XSendEvent(WMScreenDisplay(WMWidgetScreen(w)),
		   DefaultRootWindow(WMScreenDisplay(WMWidgetScreen(w))), False, SubstructureRedirectMask, &ev);
	XFlush(WMScreenDisplay(WMWidgetScreen(w)));
}

static void undo(WMWidget * w, void *data)
{
	PanelRec *rec = (PanelRec *) tprefs.currentPanel;

	/* Parameter not used, but tell the compiler that it is ok */
	(void) w;
	(void) data;

	if (!rec)
		return;

	if (rec->callbacks.undoChanges && (rec->callbacks.flags & INITIALIZED_PANEL)) {
		(*rec->callbacks.undoChanges) (tprefs.currentPanel);
	}
}

static void undoAll(WMWidget * w, void *data)
{
	int i;

	/* Parameter not used, but tell the compiler that it is ok */
	(void) w;
	(void) data;

	for (i = 0; i < tprefs.sectionCount; i++) {
		PanelRec *rec = WMGetHangedData(tprefs.sectionB[i]);

		if (rec->callbacks.undoChanges && (rec->callbacks.flags & INITIALIZED_PANEL))
			(*rec->callbacks.undoChanges) ((Panel *) rec);
	}
}

static void prepareForClose(void)
{
	int i;

	for (i = 0; i < tprefs.sectionCount; i++) {
		PanelRec *rec = WMGetHangedData(tprefs.sectionB[i]);

		if (rec->callbacks.prepareForClose && (rec->callbacks.flags & INITIALIZED_PANEL))
			(*rec->callbacks.prepareForClose) ((Panel *) rec);
	}
}

static void toggleBalloons(WMWidget *w, void *data)
{
	WMUserDefaults *udb = WMGetStandardUserDefaults();
	Bool flag;

	/* Parameter not used, but tell the compiler that it is ok */
	(void) w;
	(void) data;

	flag = WMGetButtonSelected(tprefs.balloonBtn);

	WMSetBalloonEnabled(WMWidgetScreen(tprefs.win), flag);

	WMSetUDBoolForKey(udb, flag, "BalloonHelp");
}

static void createMainWindow(WMScreen * scr)
{
	WMScroller *scroller;
	WMFont *font;
	char buffer[128];

	tprefs.win = WMCreateWindow(scr, "tprefs");
	WMResizeWidget(tprefs.win, 520, 390);
	WMSetWindowTitle(tprefs.win, _("tilemaker Preferences"));
	WMSetWindowCloseAction(tprefs.win, quit, NULL);
	WMSetWindowMaxSize(tprefs.win, 520, 390);
	WMSetWindowMinSize(tprefs.win, 520, 390);
	WMSetWindowMiniwindowTitle(tprefs.win, _("Preferences"));

	tprefs.scrollV = WMCreateScrollView(tprefs.win);
	WMResizeWidget(tprefs.scrollV, 500, 87);
	WMMoveWidget(tprefs.scrollV, 10, 10);
	WMSetScrollViewRelief(tprefs.scrollV, WRSunken);
	WMSetScrollViewHasHorizontalScroller(tprefs.scrollV, True);
	WMSetScrollViewHasVerticalScroller(tprefs.scrollV, False);
	scroller = WMGetScrollViewHorizontalScroller(tprefs.scrollV);
	WMSetScrollerArrowsPosition(scroller, WSANone);

	tprefs.buttonF = WMCreateFrame(tprefs.win);
	WMSetFrameRelief(tprefs.buttonF, WRFlat);

	WMSetScrollViewContentView(tprefs.scrollV, WMWidgetView(tprefs.buttonF));

	tprefs.undosBtn = WMCreateCommandButton(tprefs.win);
	WMResizeWidget(tprefs.undosBtn, 90, 28);
	WMMoveWidget(tprefs.undosBtn, 135, 350);
	WMSetButtonText(tprefs.undosBtn, _("Revert Page"));
	WMSetButtonAction(tprefs.undosBtn, undo, NULL);

	tprefs.undoBtn = WMCreateCommandButton(tprefs.win);
	WMResizeWidget(tprefs.undoBtn, 90, 28);
	WMMoveWidget(tprefs.undoBtn, 235, 350);
	WMSetButtonText(tprefs.undoBtn, _("Revert All"));
	WMSetButtonAction(tprefs.undoBtn, undoAll, NULL);

	tprefs.saveBtn = WMCreateCommandButton(tprefs.win);
	WMResizeWidget(tprefs.saveBtn, 80, 28);
	WMMoveWidget(tprefs.saveBtn, 335, 350);
	WMSetButtonText(tprefs.saveBtn, _("Save"));
	WMSetButtonAction(tprefs.saveBtn, save, NULL);

	tprefs.closeBtn = WMCreateCommandButton(tprefs.win);
	WMResizeWidget(tprefs.closeBtn, 80, 28);
	WMMoveWidget(tprefs.closeBtn, 425, 350);
	WMSetButtonText(tprefs.closeBtn, _("Close"));
	WMSetButtonAction(tprefs.closeBtn, quit, NULL);

	tprefs.balloonBtn = WMCreateSwitchButton(tprefs.win);
	WMResizeWidget(tprefs.balloonBtn, 200, 28);
	WMMoveWidget(tprefs.balloonBtn, 15, 350);
	WMSetButtonText(tprefs.balloonBtn, _("Balloon Help"));
	WMSetButtonAction(tprefs.balloonBtn, toggleBalloons, NULL);
	{
		WMUserDefaults *udb = WMGetStandardUserDefaults();
		Bool flag = WMGetUDBoolForKey(udb, "BalloonHelp");

		WMSetButtonSelected(tprefs.balloonBtn, flag);
		WMSetBalloonEnabled(scr, flag);
	}

	/* banner */
	tprefs.banner = WMCreateFrame(tprefs.win);
	WMResizeWidget(tprefs.banner, FRAME_WIDTH, FRAME_HEIGHT);
	WMMoveWidget(tprefs.banner, FRAME_LEFT, FRAME_TOP);
	WMSetFrameRelief(tprefs.banner, WRFlat);

	font = WMCreateFont(scr, "Lucida Sans,URW Gothic L,Times New Roman,serif"
			    ":bold:pixelsize=26:antialias=true");
	tprefs.nameL = WMCreateLabel(tprefs.banner);
	WMSetLabelTextAlignment(tprefs.nameL, WACenter);
	WMResizeWidget(tprefs.nameL, FRAME_WIDTH - 20, 60);
	WMMoveWidget(tprefs.nameL, 10, 50);
	WMSetLabelFont(tprefs.nameL, font);
	WMSetLabelText(tprefs.nameL, _("tilemaker Preferences"));
	WMReleaseFont(font);

	tprefs.versionL = WMCreateLabel(tprefs.banner);
	WMResizeWidget(tprefs.versionL, FRAME_WIDTH - 20, 20);
	WMMoveWidget(tprefs.versionL, 10, 120);
	WMSetLabelTextAlignment(tprefs.versionL, WACenter);
	sprintf(buffer, _("Version %s"), VERSION);
	WMSetLabelText(tprefs.versionL, buffer);

	tprefs.statusL = WMCreateLabel(tprefs.banner);
	WMResizeWidget(tprefs.statusL, FRAME_WIDTH - 20, 60);
	WMMoveWidget(tprefs.statusL, 10, 150);
	WMSetLabelTextAlignment(tprefs.statusL, WACenter);
	WMSetLabelText(tprefs.statusL, _("Starting..."));

	WMMapSubwidgets(tprefs.win);

	WMUnmapWidget(tprefs.undosBtn);
	WMUnmapWidget(tprefs.undoBtn);
	WMUnmapWidget(tprefs.saveBtn);
}

static void showPanel(Panel * panel)
{
	PanelRec *rec = (PanelRec *) panel;

	if (!(rec->callbacks.flags & INITIALIZED_PANEL)) {
		(*rec->callbacks.createWidgets) (panel);
		rec->callbacks.flags |= INITIALIZED_PANEL;
	}

	WMSetWindowTitle(tprefs.win, rec->sectionName);

	if (rec->callbacks.showPanel)
		(*rec->callbacks.showPanel) (panel);

	WMMapWidget(rec->box);
}

static void hidePanel(Panel * panel)
{
	PanelRec *rec = (PanelRec *) panel;

	WMUnmapWidget(rec->box);

	if (rec->callbacks.hidePanel)
		(*rec->callbacks.hidePanel) (panel);
}

static void savePanelData(Panel * panel)
{
	PanelRec *rec = (PanelRec *) panel;

	if (rec->callbacks.updateDomain) {
		(*rec->callbacks.updateDomain) (panel);
	}
}

static void changeSection(WMWidget * self, void *data)
{
	/* Parameter not used, but tell the compiler that it is ok */
	(void) self;

	if (tprefs.currentPanel == data)
		return;

	if (tprefs.currentPanel == NULL) {
		WMDestroyWidget(tprefs.nameL);
		WMDestroyWidget(tprefs.versionL);
		WMDestroyWidget(tprefs.statusL);

		WMSetFrameRelief(tprefs.banner, WRGroove);

		/*      WMMapWidget(tprefs.undosBtn);
		   WMMapWidget(tprefs.undoBtn);
		 */
		WMMapWidget(tprefs.saveBtn);
	}

	showPanel(data);

	if (tprefs.currentPanel)
		hidePanel(tprefs.currentPanel);
	tprefs.currentPanel = data;
}

char *LocateImage(const char *name)
{
	char *path;
	char *tmp = wmalloc(strlen(name) + 8);

	if (TIFFOK) {
		sprintf(tmp, "%s.tiff", name);
		path = WMPathForResourceOfType(tmp, "tiff");
	} else {
		sprintf(tmp, "%s.xpm", name);
		path = WMPathForResourceOfType(tmp, "xpm");
	}
	wfree(tmp);
	if (!path) {
		wwarning(_("could not locate image file %s"), name);
	}

	return path;
}

void CreateImages(WMScreen *scr, RContext *rc, RImage *xis, const char *file,
		WMPixmap **icon_normal, WMPixmap **icon_greyed)
{
	RImage *icon;
	char *path;
	RColor gray = { 0xae, 0xaa, 0xae, 0 };

	path = LocateImage(file);
	if (!path)
	{
		*icon_normal = NULL;
		if (icon_greyed)
			*icon_greyed = NULL;
		return;
	}

	*icon_normal = WMCreatePixmapFromFile(scr, path);
	if (!*icon_normal)
	{
		wwarning(_("could not load icon %s"), path);
		if (icon_greyed)
			*icon_greyed = NULL;
		wfree(path);
		return;
	}

	if (!icon_greyed) // Greyed-out version not requested, we are done
	{
		wfree(path);
		return;
	}

	icon = RLoadImage(rc, path, 0);
	if (!icon)
	{
		wwarning(_("could not load icon %s"), path);
		*icon_greyed = NULL;
		wfree(path);
		return;
	}
	RCombineImageWithColor(icon, &gray);
	if (xis)
	{
		RCombineImagesWithOpaqueness(icon, xis, 180);
	}
	*icon_greyed = WMCreatePixmapFromRImage(scr, icon, 127);
	if (!*icon_greyed)
	{
		wwarning(_("could not process icon %s: %s"), path, RMessageForError(RErrorCode));
	}
	RReleaseImage(icon);
	wfree(path);
}


void SetButtonAlphaImage(WMScreen *scr, WMButton *bPtr, const char *file)
{
	WMPixmap *icon;
	RColor color;
	char *iconPath;

	iconPath = LocateImage(file);

	color.red = 0xae;
	color.green = 0xaa;
	color.blue = 0xae;
	color.alpha = 0;
	if (iconPath) {
		icon = WMCreateBlendedPixmapFromFile(scr, iconPath, &color);
		if (!icon)
			wwarning(_("could not load icon file %s"), iconPath);
	} else {
		icon = NULL;
	}

	WMSetButtonImage(bPtr, icon);

	color.red = 0xff;
	color.green = 0xff;
	color.blue = 0xff;
	color.alpha = 0;
	if (iconPath) {
		icon = WMCreateBlendedPixmapFromFile(scr, iconPath, &color);
		if (!icon)
			wwarning(_("could not load icon file %s"), iconPath);
	} else {
		icon = NULL;
	}

	WMSetButtonAltImage(bPtr, icon);

	if (icon)
		WMReleasePixmap(icon);

	if (iconPath)
		wfree(iconPath);
}

void AddSection(Panel * panel, const char *iconFile)
{
	WMButton *bPtr;

	assert(tprefs.sectionCount < MAX_SECTIONS);

	bPtr = WMCreateCustomButton(tprefs.buttonF, WBBStateLightMask | WBBStateChangeMask);
	WMResizeWidget(bPtr, 64, 64);
	WMMoveWidget(bPtr, tprefs.sectionCount * 64, 0);
	WMSetButtonImagePosition(bPtr, WIPImageOnly);
	WMSetButtonAction(bPtr, changeSection, panel);
	WMHangData(bPtr, panel);

	WMSetBalloonTextForView(((PanelRec *) panel)->description, WMWidgetView(bPtr));
	SetButtonAlphaImage(WMWidgetScreen(bPtr), bPtr, iconFile);
	WMMapWidget(bPtr);

	tprefs.sectionB[tprefs.sectionCount] = bPtr;

	if (tprefs.sectionCount > 0)
		WMGroupButtons(tprefs.sectionB[0], bPtr);

	tprefs.sectionCount++;

	WMResizeWidget(tprefs.buttonF, tprefs.sectionCount * 64, 64);
}

void Initialize(WMScreen * scr)
{
	char **list;
	int i;
	char *path;
	long pid;
	Atom net_wm_pid;
	Display *dpy = WMScreenDisplay(scr);

	list = RSupportedFileFormats();
	for (i = 0; list[i] != NULL; i++) {
		if (strcmp(list[i], "TIFF") == 0) {
			TIFFOK = True;
			break;
		}
	}

	if (TIFFOK)
		path = WMPathForResourceOfType("tprefs.tiff", NULL);
	else
		path = WMPathForResourceOfType("tprefs.xpm", NULL);
	if (path) {
		RImage *tmp;

		tmp = RLoadImage(WMScreenRContext(scr), path, 0);
		if (!tmp) {
			wwarning(_("could not load image file %s:%s"), path, RMessageForError(RErrorCode));
		} else {
			WMSetApplicationIconImage(scr, tmp);
			RReleaseImage(tmp);
		}
		wfree(path);
	}

	memset(&tprefs, 0, sizeof(_tprefs));
	createMainWindow(scr);

	WMRealizeWidget(tprefs.win);

	net_wm_pid = XInternAtom(dpy, "_NET_WM_PID", False);
	pid = (long)getpid();
	XChangeProperty(dpy, WMWidgetXID(tprefs.win), net_wm_pid, XA_CARDINAL,
	                32, PropModeReplace, (unsigned char *)&pid, 1);

	WMSetWindowMiniwindowImage(tprefs.win, WMGetApplicationIconImage(scr));

	WMMapWidget(tprefs.win);
	XFlush(WMScreenDisplay(scr));
	WMSetLabelText(tprefs.statusL, _("Loading tilemaker configuration files..."));
	XFlush(WMScreenDisplay(scr));
	loadConfigurations(scr, tprefs.win);

	WMSetLabelText(tprefs.statusL, _("Initializing configuration panels..."));

	InitFocus(tprefs.banner);
	InitWindowHandling(tprefs.banner);

	InitMenuPreferences(tprefs.banner);
	InitIcons(tprefs.banner);
	InitPreferences(tprefs.banner);

	InitPaths(tprefs.banner);
	InitDocks(tprefs.banner);
	InitWorkspace(tprefs.banner);
	InitConfigurations(tprefs.banner);

	InitMenu(tprefs.banner);

#ifdef not_yet_fully_implemented
	InitKeyboardSettings(tprefs.banner);
#endif
	InitKeyboardShortcuts(tprefs.banner);
	InitAppBinds(tprefs.banner);
	InitHotCornerShortcuts(tprefs.banner);
	InitMouseSettings(tprefs.banner);

	InitAppearance(tprefs.banner);

	InitFontSimple(tprefs.banner);

#ifdef not_yet_fully_implemented
	InitThemes(tprefs.banner);
#endif
	InitExpert(tprefs.banner);

	WMRealizeWidget(tprefs.scrollV);

	WMSetLabelText(tprefs.statusL, "");
}

WMWindow *GetWindow(void)
{
	return tprefs.win;
}

static void loadConfigurations(WMScreen * scr, WMWindow * mainw)
{
	WMPropList *db, *gdb;
	char *path;
	FILE *file;
	char buffer[1024];
	char mbuf[1069]; /* Size of buffer and extra characters for the sprintfs */
	int v1, v2, v3;

	path = wdefaultspathfordomain("Tilemaker");
	TilemakerDBPath = path;

	db = WMReadPropListFromFile(path);
	if (db) {
		if (!WMIsPLDictionary(db)) {
			WMReleasePropList(db);
			db = NULL;
			sprintf(mbuf, _("tilemaker domain (%s) is corrupted!"), path);
			WMRunAlertPanel(scr, mainw, _("Error"), mbuf, _("OK"), NULL, NULL);
		}
	} else {
		sprintf(mbuf, _("Could not load tilemaker domain (%s) from defaults database."), path);
		WMRunAlertPanel(scr, mainw, _("Error"), mbuf, _("OK"), NULL, NULL);
	}

	path = getenv("WMAKER_BIN_NAME");
	if (!path)
		path = "tilemaker";
	{
		char *command;

		command = wstrconcat(path, " --version");
		file = popen(command, "r");
		wfree(command);
	}
	if (!file || !fgets(buffer, 1023, file)) {
		werror(_("could not extract version information from tilemaker"));
		wfatal(_("Make sure tilemaker is in your search path."));

		WMRunAlertPanel(scr, mainw, _("Error"),
				_
				("Could not extract version from tilemaker. Make sure it is correctly installed and is in your PATH environment variable."),
				_("OK"), NULL, NULL);
		exit(1);
	}
	if (file)
		pclose(file);

	if (sscanf(buffer, "tilemaker %i.%i.%i", &v1, &v2, &v3) != 3
	    && sscanf(buffer, "Tilemaker %i.%i.%i", &v1, &v2, &v3) != 3) {
		WMRunAlertPanel(scr, mainw, _("Error"),
				_("Could not extract version from tilemaker. "
				  "Make sure it is correctly installed and the path "
				  "where it installed is in the PATH environment "
				  "variable."), _("OK"), NULL, NULL);
		exit(1);
	}
	if (v1 == 0 && (v2 < 18 || v3 < 0)) {
		sprintf(mbuf, _("tprefs only supports tilemaker 0.18.0 or newer.\n"
				"The version installed is %i.%i.%i\n"), v1, v2, v3);
		WMRunAlertPanel(scr, mainw, _("Error"), mbuf, _("OK"), NULL, NULL);
		exit(1);

	}
	if (v1 > 1 || (v1 == 1 && (v2 > 0))) {
		sprintf(mbuf,
			_
			("tilemaker %i.%i.%i, which is installed in your system, is not fully supported by this version of tprefs."),
			v1, v2, v3);
		WMRunAlertPanel(scr, mainw, _("Warning"), mbuf, _("OK"), NULL, NULL);
	}

	{
		char *command;

		command = wstrconcat(path, " --global_defaults_path");
		file = popen(command, "r");
		wfree(command);
	}
	if (!file || !fgets(buffer, 1023, file)) {
		werror(_("could not run \"%s --global_defaults_path\"."), path);
		exit(1);
	} else {
		char *ptr;
		ptr = strchr(buffer, '\n');
		if (ptr)
			*ptr = 0;
		strcat(buffer, "/Tilemaker");
	}

	if (file)
		pclose(file);

	gdb = WMReadPropListFromFile(buffer);

	if (gdb) {
		if (!WMIsPLDictionary(gdb)) {
			WMReleasePropList(gdb);
			gdb = NULL;
			sprintf(mbuf, _("tilemaker domain (%s) is corrupted!"), buffer);
			WMRunAlertPanel(scr, mainw, _("Error"), mbuf, _("OK"), NULL, NULL);
		}
	} else {
		sprintf(mbuf, _("Could not load global tilemaker domain (%s)."), buffer);
		WMRunAlertPanel(scr, mainw, _("Error"), mbuf, _("OK"), NULL, NULL);
	}

	if (!db) {
		db = WMCreatePLDictionary(NULL, NULL);
	}
	if (!gdb) {
		gdb = WMCreatePLDictionary(NULL, NULL);
	}

	GlobalDB = gdb;

	TilemakerDB = db;
}

WMPropList *GetObjectForKey(const char *defaultName)
{
	WMPropList *object = NULL;
	WMPropList *key = WMCreatePLString(defaultName);

	object = WMGetFromPLDictionary(TilemakerDB, key);
	if (!object)
		object = WMGetFromPLDictionary(GlobalDB, key);

	WMReleasePropList(key);

	return object;
}

void SetObjectForKey(WMPropList * object, const char *defaultName)
{
	WMPropList *key = WMCreatePLString(defaultName);

	WMPutInPLDictionary(TilemakerDB, key, object);
	WMReleasePropList(key);
}

void RemoveObjectForKey(const char *defaultName)
{
	WMPropList *key = WMCreatePLString(defaultName);

	WMRemoveFromPLDictionary(TilemakerDB, key);

	WMReleasePropList(key);
}

char *GetStringForKey(const char *defaultName)
{
	WMPropList *val;

	val = GetObjectForKey(defaultName);

	if (!val)
		return NULL;

	if (!WMIsPLString(val))
		return NULL;

	return WMGetFromPLString(val);
}

WMPropList *GetArrayForKey(const char *defaultName)
{
	WMPropList *val;

	val = GetObjectForKey(defaultName);

	if (!val)
		return NULL;

	if (!WMIsPLArray(val))
		return NULL;

	return val;
}

WMPropList *GetDictionaryForKey(const char *defaultName)
{
	WMPropList *val;

	val = GetObjectForKey(defaultName);

	if (!val)
		return NULL;

	if (!WMIsPLDictionary(val))
		return NULL;

	return val;
}

int GetIntegerForKey(const char *defaultName)
{
	WMPropList *val;
	char *str;
	int value;

	val = GetObjectForKey(defaultName);

	if (!val)
		return 0;

	if (!WMIsPLString(val))
		return 0;

	str = WMGetFromPLString(val);
	if (!str)
		return 0;

	if (sscanf(str, "%i", &value) != 1)
		return 0;

	return value;
}

Bool GetBoolForKey(const char *defaultName)
{
	int value;
	char *str;

	str = GetStringForKey(defaultName);

	if (!str)
		return False;

	if (sscanf(str, "%i", &value) == 1 && value != 0)
		return True;

	if (strcasecmp(str, "YES") == 0)
		return True;

	if (strcasecmp(str, "Y") == 0)
		return True;

	return False;
}

void SetIntegerForKey(int value, const char *defaultName)
{
	WMPropList *object;
	char buffer[128];

	sprintf(buffer, "%i", value);
	object = WMCreatePLString(buffer);

	SetObjectForKey(object, defaultName);
	WMReleasePropList(object);
}

void SetStringForKey(const char *value, const char *defaultName)
{
	WMPropList *object;

	object = WMCreatePLString(value);

	SetObjectForKey(object, defaultName);
	WMReleasePropList(object);
}

void SetBoolForKey(Bool value, const char *defaultName)
{
	static WMPropList *yes = NULL, *no = NULL;

	if (!yes) {
		yes = WMCreatePLString("YES");
		no = WMCreatePLString("NO");
	}

	SetObjectForKey(value ? yes : no, defaultName);
}

void SetSpeedForKey(int speed, const char *defaultName)
{
	char *str;

	switch (speed) {
	case 0:
		str = "ultraslow";
		break;
	case 1:
		str = "slow";
		break;
	case 2:
		str = "medium";
		break;
	case 3:
		str = "fast";
		break;
	case 4:
		str = "ultrafast";
		break;
	default:
		str = NULL;
	}

	if (str)
		SetStringForKey(str, defaultName);
}

int GetSpeedForKey(const char *defaultName)
{
	char *str;
	int i;

	str = GetStringForKey(defaultName);
	if (!str)
		return 2;

	if (strcasecmp(str, "ultraslow") == 0)
		i = 0;
	else if (strcasecmp(str, "slow") == 0)
		i = 1;
	else if (strcasecmp(str, "medium") == 0)
		i = 2;
	else if (strcasecmp(str, "fast") == 0)
		i = 3;
	else if (strcasecmp(str, "ultrafast") == 0)
		i = 4;
	else {
		wwarning(_("bad speed value for option %s; using default Medium"), defaultName);
		i = 2;
	}
	return i;
}
