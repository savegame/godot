%define _app_orgname ru.sashikknox
%define _app_appname godot
%define _app_launcher_name Godot

Name:       %{_app_orgname}.%{_app_appname}
Summary:    Godot Engine debug runtime for AuroraOS
Release:    1
Version:    4.7.2
Group:      Amusements/Games
License:    MIT
URL:        https://godotengine.org
Source0:    %{name}.tar.gz

%if "%{_arch}" == "aarch64"
%define _godot_arch arm64
%else
%if "%{_arch}" == "x86_64"
%define _godot_arch x86_64
%else
%define _godot_arch arm32
%endif
%endif

%define _godot_binary bin/godot.linuxbsd.template_debug.%{_godot_arch}

# libxkbcommon is not an allowed dependency, it is shipped in the package.
%define __requires_exclude ^libxkbcommon.*$
%define __provides_exclude_from ^%{_datadir}/%{name}/lib/.*\\.so.*$

BuildRequires: gcc-c++
BuildRequires: patchelf
BuildRequires: python3-base
BuildRequires: pkgconfig
BuildRequires: pkgconfig(wayland-client)
BuildRequires: pkgconfig(wayland-cursor)
BuildRequires: pkgconfig(wayland-egl)
BuildRequires: pkgconfig(wayland-scanner)
BuildRequires: pkgconfig(xkbcommon)
BuildRequires: pkgconfig(egl)
BuildRequires: pkgconfig(libpulse)
BuildRequires: pkgconfig(dbus-1)
BuildRequires: pkgconfig(glib-2.0)
BuildRequires: pkgconfig(gio-2.0)
BuildRequires: pkgconfig(gio-unix-2.0)

%description
Godot Engine debug export template for AuroraOS. The editor uploads
projects to the device and runs them with this runtime for remote debugging.

%prep
%setup -q -n %{name}-%{version}

%build
python3 tools/scons/scripts/scons.py -j`nproc` \
    platform=linuxbsd \
    arch=%{_godot_arch} \
    target=template_debug \
    auroraos=yes \
    use_sowrap=no \
    udev=no \
    speechd=no \
    fontconfig=no \
    accesskit=no \
    openxr=no \
    disable_path_overrides=no \
    optimize=size \
    debug_symbols=no

%install
install -m 0755 -D %{_godot_binary} %{buildroot}%{_bindir}/%{name}
install -m 0755 -D %{_libdir}/libxkbcommon.so.0* -t %{buildroot}%{_datadir}/%{name}/lib/
patchelf --force-rpath --set-rpath /usr/share/%{name}/lib %{buildroot}%{_bindir}/%{name}

install -m 0644 -D misc/dist/auroraos/icons/86.png  %{buildroot}%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
install -m 0644 -D misc/dist/auroraos/icons/108.png %{buildroot}%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
install -m 0644 -D misc/dist/auroraos/icons/128.png %{buildroot}%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
install -m 0644 -D misc/dist/auroraos/icons/172.png %{buildroot}%{_datadir}/icons/hicolor/172x172/apps/%{name}.png

sed -e "s/__ORGNAME__/%{_app_orgname}/g" \
    -e "s/__APPNAME__/%{_app_appname}/g" \
    -e "s/__LAUNCHER_NAME__/%{_app_launcher_name}/g" \
    misc/dist/auroraos/godot.desktop.in > %{name}.desktop
install -m 0644 -D %{name}.desktop %{buildroot}%{_datadir}/applications/%{name}.desktop

%files
%defattr(-,root,root,-)
%attr(755,root,root) %{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
%{_datadir}/icons/hicolor/172x172/apps/%{name}.png
%{_datadir}/applications/%{name}.desktop
