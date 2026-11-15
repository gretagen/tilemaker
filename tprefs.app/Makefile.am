SUBDIRS = xpm tiff po

AUTOMAKE_OPTIONS =

wpexecbindir = @tprefs_bindir@

wpexecbin_PROGRAMS = tprefs

wpdatadir = @tprefs_datadir@

wpdata_DATA = tprefs.tiff tprefs.xpm

applicationsdir = @datadir@/applications

applications_DATA = tprefs.desktop

tprefs.desktop: tprefs.desktop.in Makefile
	$(AM_V_GEN)sed -e "s:#tprefs_bindir#:${tprefs_bindir}:" \
		       -e "s:#tprefs_datadir#:${tprefs_datadir}:" $< > $@

EXTRA_DIST = $(wpdata_DATA) \
	KeyboardSettings.c \
	Themes.c \
	tprefs.desktop.in

DISTCLEANFILES = tprefs.desktop

tprefs_SOURCES = \
	main.c \
	tprefs.c \
	tprefs.h \
	AppBinds.c \
	Appearance.c \
	Configurations.c \
	Docks.c \
	Expert.c \
	Focus.c \
	FontSimple.c \
	HotCornerShortcuts.c \
	Icons.c \
	KeyboardShortcuts.c \
	Menu.c \
	MenuPreferences.c \
	MouseSettings.c \
	Paths.c \
	Preferences.c \
	TexturePanel.c \
	TexturePanel.h \
	WindowHandling.c \
	Workspace.c \
	double.c \
	editmenu.c \
	editmenu.h \
	xmodifier.c

# not_yet_fully_implemented
#tprefs_SOURCES += \
#	KeyboardSettings.c \
#	Themes.c

AM_CFLAGS = @PANGO_CFLAGS@

AM_CPPFLAGS = -DRESOURCE_PATH=\"$(wpdatadir)\" -DWMAKER_RESOURCE_PATH=\"$(pkgdatadir)\" \
	 -I$(top_builddir)/wrlib -I$(top_srcdir)/WINGs -I$(top_builddir)/WINGs \
	 @HEADER_SEARCH_PATH@

tprefs_DEPENDENCIES = $(top_builddir)/WINGs/libWINGs.la

tprefs_LDADD = \
	$(top_builddir)/WINGs/libWINGs.la\
	$(top_builddir)/WINGs/libWUtil.la\
	$(top_builddir)/wrlib/libwraster.la \
	@XLFLAGS@ @XLIBS@ \
	@LIBM@ \
	@FCLIBS@ \
	@INTLIBS@
