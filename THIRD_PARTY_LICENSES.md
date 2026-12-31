# Third-Party Software Licenses

DeskMoor uses or bundles the following third-party components:

| Component | Version | License | Upstream |
| :--- | :--- | :--- | :--- |
| Qt (QtCore, QtGui, QtWidgets, QtSvg, QtTest) | 6.9.3 | LGPLv3 / GPLv3 | https://www.qt.io/ |
| Windows SDK & Desktop Shell COM APIs | Windows 10/11 | Microsoft Windows SDK License | https://developer.microsoft.com/windows/ |
| NSIS (Nullsoft Scriptable Install System) | 3.x | zlib/libpng & bzip2/LZMA | https://nsis.sourceforge.io/ |

## Qt LGPLv3 Compliance Notice
DeskMoor dynamically links against unmodified Qt 6 shared libraries (`Qt6Core.dll`,
`Qt6Gui.dll`, `Qt6Widgets.dll`, `Qt6Svg.dll`, etc.). Users may replace these shared
libraries with their own binary-compatible Qt 6 builds in the installation directory.
