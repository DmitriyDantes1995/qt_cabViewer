# Keep the console peer next to the executable, including in shadow builds.
CONFIG(debug, debug|release): peerConfig = debug
else: peerConfig = release
peerDir = $$OUT_PWD/cabina-model
peerDest = $$absolute_path($$DESTDIR, $$OUT_PWD)
isEmpty(DESTDIR): peerDest = $$OUT_PWD/$$peerConfig
peer.target = cabina_model
!mkpath($$peerDir): error("Cannot create CabinaModel build directory")
peer.commands = $(QMAKE) -o $$shell_quote($$peerDir/Makefile) $$shell_quote($$PWD/model/CabinaModel.pro) \
    $$shell_quote(EDITOR_DIR=$$editorDir) $$shell_quote(DESTDIR=$$peerDest) && $(MAKE) -C $$shell_quote($$peerDir) $$peerConfig
QMAKE_EXTRA_TARGETS += peer
PRE_TARGETDEPS += cabina_model
