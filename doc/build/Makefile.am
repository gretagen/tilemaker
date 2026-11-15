# The list of sources are distributed, but none are to be
# installed along with tilemaker:
EXTRA_DIST = Readme \
	Compilation.texi \
	Translations.texi

# How to re-generate automatically the top-level text files
all-local: $(top_srcdir)/INSTALL-TILEMAKER $(top_srcdir)/README.i18n

# We also re-generate the documentation when "make dist" is used, because we cannot
# be assured that the doc currently present in the directory is up-to-date, for example
# if the user did not run "make (all)" for valid reason
dist-hook: $(top_srcdir)/INSTALL-TILEMAKER $(top_srcdir)/README.i18n
	cp -f $(top_srcdir)/INSTALL-TILEMAKER $(top_distdir)/INSTALL-TILEMAKER
	cp -f $(top_srcdir)/README.i18n $(top_distdir)/README.i18n

$(top_srcdir)/INSTALL-TILEMAKER: $(srcdir)/Compilation.texi $(top_srcdir)/script/generate-txt-from-texi.sh
	$(AM_V_GEN)if test ! -e "$(top_srcdir)/INSTALL-TILEMAKER" -o -w "$(top_srcdir)/INSTALL-TILEMAKER" ; then \
	    $(top_srcdir)/script/generate-txt-from-texi.sh \
	        $(srcdir)/Compilation.texi -o $(top_srcdir)/INSTALL-TILEMAKER \
	        -d "`LANG=C date -u -r $(top_srcdir)/ChangeLog '+%d %B %Y' | sed -e 's,^0,,' `" \
	        -Dversion="$(PACKAGE_VERSION)" -e "$(PACKAGE_BUGREPORT)" ; \
	else \
	    echo "Warning: \"$(top_srcdir)/INSTALL-TILEMAKER\" is not writeable, not regenerated" ; \
	fi

$(top_srcdir)/README.i18n: $(srcdir)/Translations.texi $(top_srcdir)/script/generate-txt-from-texi.sh
	$(AM_V_GEN)if test ! -e "$(top_srcdir)/README.i18n" -o -w "$(top_srcdir)/README.i18n" ; then \
	    $(top_srcdir)/script/generate-txt-from-texi.sh \
	        $(srcdir)/Translations.texi -o $(top_srcdir)/README.i18n \
	        -d "`LANG=C date -u -r $(top_srcdir)/ChangeLog '+%d %B %Y' | sed -e 's,^0,,' `" \
	        -Dversion="$(PACKAGE_VERSION)" -e "$(PACKAGE_BUGREPORT)" ; \
	else \
	    echo "Warning: \"$(top_srcdir)/README.i18n\" is not writeable, not regenerated" ; \
	fi
