Name:     mms-engine
Summary:  MMS engine
Version:  1.1.1
Release:  1
License:  GPLv2
URL:      https://github.com/sailfishos/mms-engine
Source0:  %{name}-%{version}.tar.bz2

%define libwspcodec_version 2.2.3
%define libgofono_version 2.0.0
%define libgofonoext_version 1.0.4
%define libglibutil_version 1.0.78
%define libdbusaccess_version 1.0.10
%define libdbuslog_version 1.0.19

# Choose the default keeping in mind that libsoup3 appeared in Sailfish OS 4.6
%if 0%{!?libsoup_flavor:1}%{?sailfishos_version:1} == 011
%if 0%{?sailfishos_version} < 040600
%define libsoup_flavor 2
%endif
%endif
%{!?libsoup_flavor:%define libsoup_flavor 3}

# The minimum glib requirement depends on the libsoup flavor
%if 0%{?libsoup_flavor} > 2
%define libsoup 3
%define libsoup_version 3.4
%define min_glib_version GLIB_VERSION_2_70
%define glib_version 2.70
Requires: libsoup3 >= %{libsoup_version}
BuildRequires: pkgconfig(libsoup-3.0) >= %{libsoup_version}
BuildRequires: pkgconfig(libcares)
%else
%define libsoup 2
%define libsoup_version 2.38
%define min_glib_version GLIB_VERSION_2_34
%define glib_version 2.34
Requires: libsoup >= %{libsoup_version}
BuildRequires: pkgconfig(libsoup-2.4) >= %{libsoup_version}
%endif

Requires: dbus
Requires: ofono
Requires: systemd
Requires: mapplauncherd
Requires: glib2 >= %{glib_version}
Requires: libwspcodec >= %{libwspcodec_version}
Requires: libgofono >= %{libgofono_version}
Requires: libgofonoext >= %{libgofonoext_version}
Requires: libglibutil >= %{libglibutil_version}
Requires: libdbusaccess >= %{libdbusaccess_version}
Requires: libdbuslogserver-gio >= %{libdbuslog_version}
Requires(post): glib2
Requires(postun): glib2

BuildRequires: file-devel
BuildRequires: libjpeg-turbo-devel
BuildRequires: gmime-devel
BuildRequires: pkgconfig
BuildRequires: pkgconfig(systemd)
BuildRequires: pkgconfig(dconf)
BuildRequires: pkgconfig(libpng)
BuildRequires: pkgconfig(libexif)
BuildRequires: pkgconfig(glib-2.0) >= %{glib_version}
BuildRequires: pkgconfig(libwspcodec) >= %{libwspcodec_version}
BuildRequires: pkgconfig(libgofono) >= %{libgofono_version}
BuildRequires: pkgconfig(libgofonoext) >= %{libgofonoext_version}
BuildRequires: pkgconfig(libglibutil) >= %{libglibutil_version}
BuildRequires: pkgconfig(libdbusaccess) >= %{libdbusaccess_version}
BuildRequires: pkgconfig(libdbuslogserver-gio) >= %{libdbuslog_version}
#BuildRequires: pkgconfig(ImageMagick)
BuildRequires: pkgconfig(Qt5Gui)

# license macro requires rpm >= 4.11
BuildRequires: pkgconfig(rpm)
%define license_support %(pkg-config --exists 'rpm >= 4.11'; echo $?)

# make_build macro appeared in rpm 4.12
%{!?make_build:%define make_build make %{_smp_mflags}}

# Choose gmime version
%define gmime_v2 %(rpm -q gmime | grep -q gmime-2; echo $?)
%if %{gmime_v2} == 0
%define gmime_pkg gmime-2.6
%else
%define gmime_pkg gmime-3.0
%endif

%define exe mms-engine
%define schema org.nemomobile.mms.sim
%define dbusname org.nemomobile.MmsEngine
%define userservice mms-engine
%define privilegesfile mms-engine.privileges
%define privilegesdir %{_datadir}/mapplauncherd/privileges.d
%define dbusconfig %{_datadir}/dbus-1/system-services
%define dbuspolicy %{_sysconfdir}/dbus-1/system.d
%define glibschemas  %{_datadir}/glib-2.0/schemas

# Activation method:
%define pushconfig %{_sysconfdir}/ofono/push_forwarder.d

%description
MMS engine handles encoding, decoding, uploading and downloading
of MMS messages.

%package tools
Summary: MMS tools

%description tools
MMS command line utilities

%prep
%setup -q -n %{name}-%{version}

%build
%make_build \
  KEEP_SYMBOLS=1 \
  MMS_ENGINE_VERSION="%{version}" \
  MIN_GLIB_VERSION="%{min_glib_version}" \
  LIBSOUP="%{libsoup}" \
  GMIME_PKG="%{gmime_pkg}" \
  release
%make_build -C tools KEEP_SYMBOLS=1 release

%install
install -d %{buildroot}%{_bindir}
install -d %{buildroot}%{_sbindir}
install -d %{buildroot}%{_unitdir}
install -d %{buildroot}%{_userunitdir}
install -d %{buildroot}%{dbusconfig}
install -d %{buildroot}%{dbuspolicy}
install -d %{buildroot}%{pushconfig}
install -d %{buildroot}%{glibschemas}
install -d %{buildroot}%{privilegesdir}
install -m 755 src/build/release/%{exe} %{buildroot}%{_sbindir}/
install -m 644 src/%{userservice}.service %{buildroot}%{_userunitdir}/
install -m 644 src/%{dbusname}.service %{buildroot}%{dbusconfig}/
install -m 644 src/%{dbusname}.dbus.conf %{buildroot}%{dbuspolicy}/%{dbusname}.conf
install -m 644 src/%{dbusname}.push.conf %{buildroot}%{pushconfig}/%{dbusname}.conf
install -m 644 src/%{privilegesfile} %{buildroot}%{privilegesdir}
install -m 644 src/%{schema}.gschema.xml %{buildroot}%{glibschemas}/
install -m 755 tools/mms-dump/build/release/mms-dump %{buildroot}%{_bindir}
install -m 755 tools/mms-send/build/release/mms-send %{buildroot}%{_bindir}

%post
glib-compile-schemas %{glibschemas}
setcap cap_net_admin+ep %{_sbindir}/%{exe}

%postun
glib-compile-schemas %{glibschemas}

%check
make GMIME_PKG="%{gmime_pkg}" TEST_OPTS=-v test

%files
%config %{glibschemas}/%{schema}.gschema.xml
%config %{dbuspolicy}/%{dbusname}.conf
%config %{pushconfig}/%{dbusname}.conf
%{privilegesdir}/%{privilegesfile}
%{dbusconfig}/%{dbusname}.service
%{_userunitdir}/%{userservice}.service
%{_sbindir}/%{exe}
%if %{license_support} == 0
%license LICENSE.GPL2
%endif

%files tools
%{_bindir}/mms-dump
%{_bindir}/mms-send
