; Instalador de Lyman Bar Analyzer (Windows, VST3 + Standalone)
; Lo compila GitHub Actions con Inno Setup 6:
;   iscc /DAppVersion=1.7.0 /DSourceVst3="ruta\Lyman Bar Analyzer.vst3" installer\LymanBarAnalyzer.iss
; 1.7: si existe el .exe del standalone (target BarSpectrumAnalyzer_Standalone)
; tambien se instala, con acceso en el menu Inicio. Si no existe, el
; instalador sale igual que antes (solo VST3).
; 1.7.1: la app independiente es opcional (casilla marcada por omision) y hay
; una casilla de acceso en el escritorio (desmarcada). Si alguien la desmarca
; al actualizar, se quita la app de una version anterior.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceVst3
  #define SourceVst3 "..\build\BarSpectrumAnalyzer_artefacts\Release\VST3\Lyman Bar Analyzer.vst3"
#endif

#ifndef SourceStandalone
  #define SourceStandalone SourcePath + "..\build\BarSpectrumAnalyzer_artefacts\Release\Standalone\Lyman Bar Analyzer.exe"
#endif
#if FileExists(SourceStandalone)
  #define WithStandalone
#endif

; Manual en PDF (opcional en el instalador): docs\manual\ en el repo.
; Se instala el del idioma elegido; si un PDF no existe, esa opcion no sale.
#ifndef SourceManualEn
  #define SourceManualEn SourcePath + "..\docs\manual\Lyman-Bar-Analyzer-Manual-EN.pdf"
#endif
#ifndef SourceManualEs
  #define SourceManualEs SourcePath + "..\docs\manual\Lyman-Bar-Analyzer-Manual-ES.pdf"
#endif
#if FileExists(SourceManualEn) && FileExists(SourceManualEs)
  #define WithManual
#endif

; Icono (1.7): el del standalone, tambien para el instalador y el desinstalador
#ifndef SourceIcon
  #define SourceIcon SourcePath + "..\assets\icon\lyman.ico"
#endif
#if FileExists(SourceIcon)
  #define WithIcon
#endif

#define AppName "Lyman Bar Analyzer"
#define AppDir "{commonpf64}\Blacklight Spectrum Tools\Lyman Bar Analyzer"
#define Publisher "Blacklight Spectrum Tools"

[Setup]
; Identificador fijo: no cambiarlo, asi las versiones nuevas se instalan encima
AppId={{6F2B8E4A-3C1D-4B7E-9A55-1D0C8E7F4A21}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#Publisher}
AppPublisherURL=https://github.com/blacklight-spectrum-tools
AppSupportURL=https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/issues
AppUpdatesURL=https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/releases
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
Uninstallable=yes
#ifdef WithStandalone
UninstallDisplayName={#AppName}
#else
UninstallDisplayName={#AppName} (VST3)
#endif
CreateUninstallRegKey=yes
#ifdef WithIcon
SetupIconFile={#SourceIcon}
UninstallDisplayIcon={#AppDir}\lyman.ico
#endif
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=Lyman-Bar-Analyzer-{#AppVersion}-Windows-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
english.TaskManual=Install the user manual (PDF) with a shortcut in the Start menu
spanish.TaskManual=Instalar el manual de uso (PDF) con un acceso en el menú Inicio
english.OpenManual=Open the manual now
spanish.OpenManual=Abrir el manual ahora
english.ManualName=Lyman Bar Analyzer Manual
spanish.ManualName=Manual de Lyman Bar Analyzer
english.TaskStandalone=Standalone app: measure without opening your DAW (microphone, line input or what your PC is playing)
spanish.TaskStandalone=App independiente: mide sin abrir tu DAW (micrófono, entrada de línea o lo que suena en tu PC)
english.TaskDesktop=Desktop shortcut for the app
spanish.TaskDesktop=Acceso directo de la app en el escritorio
english.GroupOptional=Optional:
spanish.GroupOptional=Opcional:

#if defined(WithStandalone) || defined(WithManual)
[Tasks]
#endif
#ifdef WithStandalone
Name: "standalone"; Description: "{cm:TaskStandalone}"; GroupDescription: "{cm:GroupOptional}"
Name: "standalone\desktopicon"; Description: "{cm:TaskDesktop}"; GroupDescription: "{cm:GroupOptional}"; Flags: unchecked
#endif
#ifdef WithManual
Name: "manual"; Description: "{cm:TaskManual}"; GroupDescription: "{cm:GroupOptional}"
#endif

[Messages]
#ifdef WithStandalone
english.ReadyLabel1=Lyman will be installed in your VST3 folder (C:\Program Files\Common Files\VST3), plus the options you chose. If you already have Lyman, the old version is replaced (your projects and settings are kept). Close your DAW before continuing, then rescan plug-ins.
spanish.ReadyLabel1=Lyman se instalará en tu carpeta VST3 (C:\Program Files\Common Files\VST3), más las opciones que elegiste. Si ya tienes Lyman, la versión anterior se reemplaza (tus proyectos y ajustes se conservan). Cierra tu DAW antes de continuar y después vuelve a buscar plugins.
#else
english.ReadyLabel1=Lyman will be installed in your VST3 folder (C:\Program Files\Common Files\VST3). If you already have Lyman, the old version is replaced (your projects and settings are kept). Close your DAW before continuing, then rescan plug-ins.
spanish.ReadyLabel1=Lyman se instalará en tu carpeta VST3 (C:\Program Files\Common Files\VST3). Si ya tienes Lyman, la versión anterior se reemplaza (tus proyectos y ajustes se conservan). Cierra tu DAW antes de continuar y después vuelve a buscar plugins.
#endif

[InstallDelete]
; Antes de copiar, se borra la version anterior completa: la nueva queda
; limpia, sin archivos viejos dentro del .vst3
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
#ifdef WithStandalone
; Si al actualizar se desmarca la app, se quita la de la version anterior
Type: files; Name: "{#AppDir}\{#AppName}.exe"; Tasks: not standalone
Type: files; Name: "{commonprograms}\{#AppName}.lnk"; Tasks: not standalone
#endif

[Files]
; El .vst3 es una carpeta (bundle): se copia completa
Source: "{#SourceVst3}\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef WithStandalone
; Standalone: mide el microfono, la entrada de linea o un cable virtual
Source: "{#SourceStandalone}"; DestDir: "{#AppDir}"; Tasks: standalone; Flags: ignoreversion

#endif
#ifdef WithIcon
Source: "{#SourceIcon}"; DestDir: "{#AppDir}"; Flags: ignoreversion
#endif
#ifdef WithManual
Source: "{#SourceManualEn}"; DestDir: "{#AppDir}"; DestName: "Lyman-Bar-Analyzer-Manual.pdf"; Languages: english; Tasks: manual; Flags: ignoreversion
Source: "{#SourceManualEs}"; DestDir: "{#AppDir}"; DestName: "Lyman-Bar-Analyzer-Manual.pdf"; Languages: spanish; Tasks: manual; Flags: ignoreversion
#endif

#if defined(WithStandalone) || defined(WithManual)
[Icons]
#endif
#ifdef WithStandalone
Name: "{commonprograms}\{#AppName}"; Filename: "{#AppDir}\{#AppName}.exe"; Tasks: standalone
Name: "{commondesktop}\{#AppName}"; Filename: "{#AppDir}\{#AppName}.exe"; Tasks: standalone\desktopicon
#endif
#ifdef WithManual
Name: "{commonprograms}\{cm:ManualName}"; Filename: "{#AppDir}\Lyman-Bar-Analyzer-Manual.pdf"; Tasks: manual

[Run]
Filename: "{#AppDir}\Lyman-Bar-Analyzer-Manual.pdf"; Description: "{cm:OpenManual}"; Tasks: manual; Flags: postinstall shellexec skipifsilent unchecked nowait
#endif

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
#if defined(WithStandalone) || defined(WithManual) || defined(WithIcon)
Type: dirifempty; Name: "{#AppDir}"
Type: dirifempty; Name: "{commonpf64}\{#Publisher}"
#endif
