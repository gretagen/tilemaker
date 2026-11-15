pkgconf_DATA = WMRootMenu WMWindowAttributes Tilemaker WMState WMGLOBAL

wpexecbindir = @tprefs_bindir@

EXTRA_DIST = WMGLOBAL WMWindowAttributes.in Tilemaker.in WMState.in

CLEANFILES = WMWindowAttributes Tilemaker WMState WMRootMenu

WMWindowAttributes: $(srcdir)/WMWindowAttributes.in Makefile
	$(AM_V_GEN)sed -e "s:#extension#:@ICONEXT@:" \
		$(srcdir)/WMWindowAttributes.in > WMWindowAttributes ; \
	chmod 644 WMWindowAttributes

Tilemaker: $(srcdir)/Tilemaker.in Makefile
	$(AM_V_GEN)sed -e "s:#pkgdatadir#:$(pkgdatadir):" \
		-e "s:#pixmapdir#:$(pixmapdir):" $(srcdir)/Tilemaker.in \
		> Tilemaker ; \
	chmod 644 Tilemaker

WMState: $(srcdir)/WMState.in Makefile
	$(AM_V_GEN)sed -e "s:#tprefs#:$(wpexecbindir)/tprefs:" $(srcdir)/WMState.in > WMState ; \
	chmod 644 WMState

WMRootMenu: ./../plmenu
	$(AM_V_GEN)cp -f ./../plmenu WMRootMenu
