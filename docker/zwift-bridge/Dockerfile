# Zwift Bridge: the desktop app on a virtual screen, shown in the browser by noVNC.
# Build from the root of the repository, with the submodules: see README.md here.
FROM ubuntu:24.04 AS build
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++ make perl git qt5-qmake qttools5-dev-tools \
        qtbase5-dev qtbase5-private-dev qtdeclarative5-dev qtquickcontrols2-5-dev \
        qtconnectivity5-dev qtpositioning5-dev qtlocation5-dev qtmultimedia5-dev \
        libqt5charts5-dev libqt5networkauth5-dev libqt5websockets5-dev \
        libqt5texttospeech5-dev libqt5serialport5-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
# The web pages of the app need QtHttpServer, which Ubuntu does not package.
# It only uses the public headers of QtWebSockets; Ubuntu does not ship the private ones.
RUN cp qHttpServerBin/5.15.2/headers/* src/qthttpserver/src/3rdparty/http-parser/ \
    && cd src/qthttpserver \
    && sed -i 's/websockets-private/websockets/' src/httpserver/httpserver.pro \
    && perl /usr/lib/qt5/bin/syncqt.pl -version 5.12.0 . \
    && qmake && make -j"$(nproc)" && make install
# Without link time optimization: it needs more memory than a small server has free
RUN cd src \
    && qmake -o Makefile.lib qdomyos-zwift-lib.pro -after CONFIG-=ltcg && make -f Makefile.lib -j4 \
    && qmake -o Makefile.app qdomyos-zwift.pro -after CONFIG-=ltcg && make -f Makefile.app -j4
RUN mkdir -p /out/lib && cp src/qdomyos-zwift /out/ \
    && cp -a /usr/lib/x86_64-linux-gnu/libQt5HttpServer.so* /usr/lib/x86_64-linux-gnu/libQt5SslServer.so* /out/lib/

FROM ubuntu:24.04
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates tzdata dbus bluez procps \
        tigervnc-standalone-server tigervnc-tools openbox novnc websockify \
        fonts-dejavu-core fonts-inter fonts-noto-core libgl1-mesa-dri \
        libqt5bluetooth5 libqt5charts5 libqt5concurrent5t64 libqt5location5 libqt5location5-plugins \
        libqt5multimedia5 libqt5multimedia5-plugins libqt5multimediaquick5 libqt5multimediawidgets5 \
        libqt5networkauth5 libqt5positioning5 libqt5positioning5-plugins libqt5quickcontrols2-5 \
        libqt5serialport5 libqt5sql5-sqlite libqt5svg5 libqt5texttospeech5 libqt5websockets5 libqt5widgets5t64 libqt5xml5t64 \
        qml-module-qtquick2 qml-module-qtquick-window2 qml-module-qtquick-layouts \
        qml-module-qtquick-controls qml-module-qtquick-controls2 qml-module-qtquick-templates2 \
        qml-module-qtquick-dialogs qml-module-qtquick-privatewidgets qml-module-qtgraphicaleffects \
        qml-module-qtcharts qml-module-qtmultimedia qml-module-qtlocation qml-module-qtpositioning \
        qml-module-qt-labs-settings qml-module-qt-labs-platform qml-module-qt-labs-folderlistmodel \
        qml-module-qt-labs-calendar qml-module-qtqml qml-module-qtqml-models2 \
    && rm -rf /var/lib/apt/lists/*
COPY --from=build /out/lib/ /usr/lib/x86_64-linux-gnu/
COPY --from=build /out/qdomyos-zwift /usr/local/bin/qdomyos-zwift
COPY docker/zwift-bridge/entrypoint.sh /entrypoint.sh
COPY docker/zwift-bridge/index.html /usr/share/novnc/index.html
COPY docker/zwift-bridge/openbox.xml /etc/zwift-bridge/openbox.xml
RUN chmod +x /entrypoint.sh && ldconfig
# Advertise every 100 to 150 ms (in steps of 0.625 ms), so that Zwift finds the treadmill quickly: Linux waits 1.28 s
RUN sed -i -e 's/^#MinAdvertisementInterval=.*/MinAdvertisementInterval=160/' \
        -e 's/^#MaxAdvertisementInterval=.*/MaxAdvertisementInterval=240/' /etc/bluetooth/main.conf \
    && grep -q '^MaxAdvertisementInterval=240' /etc/bluetooth/main.conf
# Settings, workouts and history. The app keeps its files in the folder it runs in.
ENV HOME=/config WEB_PORT=6080
VOLUME /config
WORKDIR /config
ENTRYPOINT ["/entrypoint.sh"]
