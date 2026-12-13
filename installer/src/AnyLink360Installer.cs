using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Reflection;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace AnyLink360Installer
{
    public class InstallerForm : Form
    {
        private readonly Color Bg = Color.FromArgb(24, 26, 32);
        private readonly Color Card = Color.FromArgb(34, 38, 48);
        private readonly Color Green = Color.FromArgb(16, 185, 129);
        private readonly Color Red = Color.FromArgb(239, 68, 68);
        private readonly Color Amber = Color.FromArgb(245, 158, 11);

        private Panel pnlContent;
        private Button btnNext, btnBack, btnCancel;
        private Label lblTitle, lblSub;
        private int currentPage = 0;

        // Paso 1: tipo de hack
        private RadioButton rbRgh, rbXeu;
        private CheckBox chkXboxWirelessFw;
        private Label lblP1FwHint;
        // Paso 2: destino
        private RadioButton rbDrive, rbFtp;
        private ComboBox cmbDrive;
        private Label lblDriveInfo;
        private TextBox txtIp, txtUser, txtPass;
        // Paso 3: conflictos
        private ListView lvConflicts;
        private CheckBox chkRemove;
        private Label lblConflictInfo;
        // Paso 4: instalacion
        private ProgressBar progress;
        private TextBox txtLog;
        // Etiquetas traducibles (para poder actualizar su texto al cambiar idioma)
        private Label lblP1Title, lblP1Hint;
        private Label lblP2Title, lblP2FtpData, lblP2Ip, lblP2User, lblP2Pass;
        private Label lblP3Title, lblP4Title;

        private string baseDir;
        private string tempPayloadDir;
        private bool useFtp;
        private string driveRoot = "";
        private string ftpHost = "", ftpUser = "xbox", ftpPass = "xbox";
        private string launchRaw = "";
        private string launchFtpPath = "/Hdd1/launch.ini";
        private readonly string ftpRootPath = "/Hdd1";
        private List<Tuple<string, string>> conflicts = new List<Tuple<string, string>>(); // (slot, plugin)
        private int selectedSlot = -1; // -1 = auto (primer slot vacio); 1..5 = slot manual
        private ComboBox cmbLang;
        private int currentLang = 0; // 0 = EN por defecto

        // Claves de texto: titulo, atras, siguiente, instalar, salir, p1_titulo,
        // p1_rgh, p1_xeu, p1_hint, p2_titulo, p2_drive, p2_ftp, p2_ftpData,
        // p2_ip, p2_user, p2_pass, p3_titulo, p3_remove, p3_hint, p4_titulo,
        // auto, empty, conflict
        private static readonly string[][] kTr = new string[7][] {
            // EN
            new[] { "AnyLink 360 v3.0 - Installer", "Back", "Next >", "Install", "Exit",
                "Select your console's hack type:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (or BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "The installer will copy the correct plugin variant for your choice.",
                "How is the Xbox 360 internal hard drive connected?",
                "Drive mounted on this PC (USB/SATA)", "Via FTP (network)",
                "FTP data (only if you choose FTP):", "Xbox IP:", "User:", "Password:",
                "Select the DashLaunch slot for AnyLink 360:",
                "Remove conflicting plugins (UsbdSecPatch / hiddriver / AmpJack xw,xa) from ALL slots",
                "Green = empty | Red = conflict. Choose \"Auto\" to use the first empty slot, or select a specific slot to install there (its content will be replaced).",
                "Installation progress:", "First empty slot (recommended)", "(empty)", "[CONFLICT]",
                "Previous configuration removed (the plugin will use defaults).",
                "Starting installation...", "ERROR: {0} not found next to the installer.",
                "Removed {0} conflicting plugin(s) from launch.ini.",
                "Copying plugin (AnyLink360.xex)...", "Copying Manager (replacing the previous one)...",
                "Manager installed.", "WARNING: could not copy the Manager: {0}",
                "WARNING: Manager not found next to the installer.",
                "Copying Aurora assets...", "Copying Bluetooth firmware...",
                "Installation complete. Reboot the console.", "ERROR: {0}",
                "WARNING: no free slot (plugin1..plugin5 in use). Add it manually.",
                "AnyLink360.xex registered in slot plugin{0}.",
                "WARNING: {0} is a USB flash drive (Removable).\nAnyLink 360 does NOT work from USB: it can crash the console.\nYou need the internal HDD (Hdd1:).",
                "WARNING: {0} looks like an external drive.\nInstalling to external/USB can crash the console.\nUse the internal HDD (Hdd1:).",
                "{0} -> internal HDD detected (Fixed).\nCorrect: this is where AnyLink 360 should go.",
                "Enter the Xbox IP.", "Choose a drive.",
                "The destination {0} is NOT the internal HDD.\n\nInstalling to USB or external drive can CRASH the console.\n\nIf you don't have the internal HDD, you can't install safely.\n\nDo you want to continue anyway (at your own risk)?",
                "Warning", "Copying EQ & AmpJack presets (xw.presets)...",
                "Download official Xbox Wireless Adapter for Windows firmware from Microsoft (optional, requires internet)",
                "Only needed if you use Microsoft's Xbox Wireless Adapter USB dongle (02FE / 02E6).",
                "Downloading Xbox Wireless Adapter firmware from Microsoft ({0})...",
                "Xbox Wireless Adapter firmware installed ({0}).",
                "WARNING: could not download Xbox Wireless Adapter firmware ({0}): {1}",
                "SHA256 checksum mismatch: got {0}" },
            // ES
            new[] { "AnyLink 360 v3.0 - Instalador", "Atras", "Siguiente >", "Instalar", "Salir",
                "Selecciona el tipo de hack de tu consola:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (o BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "El instalador copiara la variante correcta del plugin segun tu eleccion.",
                "Como esta conectado el disco duro interno de la Xbox 360?",
                "Disco montado en este PC (USB/SATA)", "Por FTP (red)",
                "Datos FTP (solo si eliges FTP):", "IP Xbox:", "Usuario:", "Clave:",
                "Selecciona el slot de DashLaunch para AnyLink 360:",
                "Quitar plugins conflictivos (UsbdSecPatch / hiddriver / AmpJack xw,xa) de TODOS los slots",
                "Verde = vacio | Rojo = conflicto. Elige \"Auto\" para usar el primer slot vacio, o selecciona un slot concreto para instalarlo ahi (se reemplazara su contenido).",
                "Progreso de la instalacion:", "Primer slot vacio (recomendado)", "(vacio)", "[CONFLICTO]",
                "Configuracion anterior borrada (el plugin usara valores por defecto).",
                "Iniciando instalacion...", "ERROR: no se encontro {0} junto al instalador.",
                "Se quitaron {0} plugin(s) conflictivos de launch.ini.",
                "Copiando plugin (AnyLink360.xex)...", "Copiando Manager (reemplaza el anterior)...",
                "Manager instalado.", "AVISO: no se pudo copiar el Manager: {0}",
                "AVISO: Manager no encontrado junto al instalador.",
                "Copiando assets de Aurora...", "Copiando firmware Bluetooth...",
                "Instalacion completada. Reinicia la consola.", "ERROR: {0}",
                "AVISO: no hay slot libre (plugin1..plugin5 ocupados). Anadelo a mano.",
                "AnyLink360.xex registrado en el slot plugin{0}.",
                "ATENCION: {0} es una memoria USB (Removable).\nAnyLink 360 NO funciona en USB: puede crashear la consola.\nNecesitas el HDD interno (Hdd1:).",
                "AVISO: {0} parece un disco externo.\nInstalar en un disco externo/USB puede crashear la consola.\nUsa el HDD interno (Hdd1:).",
                "{0} -> HDD interno detectado (Fixed).\nCorrecto: aqui es donde debe ir AnyLink 360.",
                "Introduce la IP de la Xbox.", "Elige una unidad.",
                "El destino {0} NO es el HDD interno.\n\nInstalar en USB o disco externo puede CRASHEAR la consola.\n\nSi no tienes el HDD interno, no podras instalarlo de forma segura.\n\nQuieres continuar de todos modos (bajo tu riesgo)?",
                "Advertencia", "Copiando presets de EQ y AmpJack (xw.presets)...",
                "Descargar firmware oficial del Xbox Wireless Adapter for Windows desde Microsoft (opcional, requiere internet)",
                "Solo necesario si usas el dongle USB Xbox Wireless Adapter de Microsoft (02FE / 02E6).",
                "Descargando firmware de Xbox Wireless Adapter desde Microsoft ({0})...",
                "Firmware de Xbox Wireless Adapter instalado ({0}).",
                "AVISO: no se pudo descargar el firmware de Xbox Wireless Adapter ({0}): {1}",
                "Error de verificacion SHA256: obtenido {0}" },
            // PT
            new[] { "AnyLink 360 v3.0 - Instalador", "Voltar", "Avancar >", "Instalar", "Sair",
                "Selecione o tipo de hack da sua consola:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (ou BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "O instalador copiara a variante correta do plugin conforme sua escolha.",
                "Como o disco rigido interno do Xbox 360 esta conectado?",
                "Disco montado neste PC (USB/SATA)", "Por FTP (rede)",
                "Dados FTP (apenas se escolher FTP):", "IP Xbox:", "Usuario:", "Senha:",
                "Selecione o slot do DashLaunch para o AnyLink 360:",
                "Remover plugins conflitantes (UsbdSecPatch / hiddriver / AmpJack xw,xa) de TODOS os slots",
                "Verde = vazio | Vermelho = conflito. Escolha \"Auto\" para usar o primeiro slot vazio, ou selecione um slot especifico.",
                "Progresso da instalacao:", "Primeiro slot vazio (recomendado)", "(vazio)", "[CONFLITO]",
                "Configuracao anterior removida (o plugin usara valores padrao).",
                "Iniciando instalacao...", "ERRO: {0} nao encontrado junto ao instalador.",
                "Removidos {0} plugin(s) conflitantes do launch.ini.",
                "Copiando plugin (AnyLink360.xex)...", "Copiando Manager (substituindo o anterior)...",
                "Manager instalado.", "AVISO: nao foi possivel copiar o Manager: {0}",
                "AVISO: Manager nao encontrado junto ao instalador.",
                "Copiando assets do Aurora...", "Copiando firmware Bluetooth...",
                "Instalacao concluida. Reinicie o console.", "ERRO: {0}",
                "AVISO: nenhum slot livre (plugin1..plugin5 em uso). Adicione manualmente.",
                "AnyLink360.xex registrado no slot plugin{0}.",
                "ATENCAO: {0} e uma memoria USB (Removable).\nAnyLink 360 NAO funciona em USB: pode travar o console.\nVoce precisa do HDD interno (Hdd1:).",
                "AVISO: {0} parece um disco externo.\nInstalar em disco externo/USB pode travar o console.\nUse o HDD interno (Hdd1:).",
                "{0} -> HDD interno detectado (Fixed).\nCorreto: e aqui que o AnyLink 360 deve ficar.",
                "Digite o IP do Xbox.", "Escolha uma unidade.",
                "O destino {0} NAO e o HDD interno.\n\nInstalar em USB ou disco externo pode TRAVAR o console.\n\nSe voce nao tem o HDD interno, nao podera instalar com seguranca.\n\nDeseja continuar mesmo assim (por sua conta e risco)?",
                "Aviso", "Copiando predefinicoes EQ e AmpJack (xw.presets)...",
                "Baixar firmware oficial do Xbox Wireless Adapter for Windows da Microsoft (opcional, requer internet)",
                "Necessario apenas se voce usar o dongle USB Xbox Wireless Adapter da Microsoft (02FE / 02E6).",
                "Baixando firmware do Xbox Wireless Adapter da Microsoft ({0})...",
                "Firmware do Xbox Wireless Adapter instalado ({0}).",
                "AVISO: nao foi possivel baixar o firmware do Xbox Wireless Adapter ({0}): {1}",
                "Erro de verificacao SHA256: obtido {0}" },
            // FR
            new[] { "AnyLink 360 v3.0 - Installateur", "Retour", "Suivant >", "Installer", "Quitter",
                "Selectionnez le type de hack de votre console :", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (ou BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "L'installateur copiera la bonne variante du plugin selon votre choix.",
                "Comment le disque dur interne de la Xbox 360 est-il connecte ?",
                "Disque monte sur ce PC (USB/SATA)", "Par FTP (reseau)",
                "Donnees FTP (uniquement si vous choisissez FTP) :", "IP Xbox :", "Utilisateur :", "Mot de passe :",
                "Selectionnez le slot DashLaunch pour AnyLink 360 :",
                "Supprimer les plugins conflictuels (UsbdSecPatch / hiddriver / AmpJack xw,xa) de TOUS les slots",
                "Vert = vide | Rouge = conflit. Choisissez \"Auto\" pour utiliser le premier slot vide, ou selectionnez un slot precis.",
                "Progression de l'installation :", "Premier slot vide (recommande)", "(vide)", "[CONFLIT]",
                "Configuration precedente supprimee (le plugin utilisera les valeurs par defaut).",
                "Demarrage de l'installation...", "ERREUR : {0} introuvable a cote de l'installateur.",
                "{0} plugin(s) conflictuel(s) supprime(s) de launch.ini.",
                "Copie du plugin (AnyLink360.xex)...", "Copie du Manager (remplacement de l'ancien)...",
                "Manager installe.", "AVERTISSEMENT : impossible de copier le Manager : {0}",
                "AVERTISSEMENT : Manager introuvable a cote de l'installateur.",
                "Copie des assets Aurora...", "Copie du firmware Bluetooth...",
                "Installation terminee. Redemarrez la console.", "ERREUR : {0}",
                "AVERTISSEMENT : aucun slot libre (plugin1..plugin5 utilises). Ajoutez-le manuellement.",
                "AnyLink360.xex enregistre dans le slot plugin{0}.",
                "ATTENTION : {0} est une cle USB (Removable).\nAnyLink 360 ne fonctionne PAS en USB : la console peut planter.\nVous avez besoin du HDD interne (Hdd1:).",
                "AVERTISSEMENT : {0} semble etre un disque externe.\nL'installation sur externe/USB peut planter la console.\nUtilisez le HDD interne (Hdd1:).",
                "{0} -> HDD interne detecte (Fixed).\nCorrect : c'est ici que AnyLink 360 doit aller.",
                "Entrez l'IP de la Xbox.", "Choisissez un lecteur.",
                "La destination {0} n'est PAS le HDD interne.\n\nInstaller sur USB ou disque externe peut PLANTER la console.\n\nSi vous n'avez pas le HDD interne, vous ne pouvez pas installer en securite.\n\nVoulez-vous continuer quand meme (a vos risques) ?",
                "Avertissement", "Copie des presets EQ et AmpJack (xw.presets)...",
                "Telecharger le firmware officiel du Xbox Wireless Adapter for Windows depuis Microsoft (optionnel, internet requis)",
                "Uniquement necessaire si vous utilisez le dongle USB Xbox Wireless Adapter de Microsoft (02FE / 02E6).",
                "Telechargement du firmware Xbox Wireless Adapter depuis Microsoft ({0})...",
                "Firmware Xbox Wireless Adapter installe ({0}).",
                "AVERTISSEMENT : impossible de telecharger le firmware Xbox Wireless Adapter ({0}) : {1}",
                "Erreur SHA256 : recu {0}" },
            // RU
            new[] { "AnyLink 360 v3.0 - Ustanovshchik", "Nazad", "Daleye >", "Ustanovit", "Vykhod",
                "Vyberite tip vzloma vashey konsoli:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (ili BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "Ustanovshchik skopiruyet pravilnyy variant plagina.",
                "Kak podklyuchen vnutrenniy zhestkiy disk Xbox 360?",
                "Disk, smontirovannyy na etom PK (USB/SATA)", "Cherez FTP (set)",
                "Dannye FTP (tolko esli vy vybrali FTP):", "IP Xbox:", "Polzovatel:", "Parol:",
                "Vyberite slot DashLaunch dlya AnyLink 360:",
                "Udalit konfliktnyye plaginy (UsbdSecPatch / hiddriver / AmpJack xw,xa) iz VSEKH slotov",
                "Zelenyy = pustoy | Krasnyy = konflikt. Vyberite \"Auto\" dlya pervogo pustogo slota.",
                "Progress ustanovki:", "Pervyy pustoy slot (rekomenduyetsya)", "(pustoy)", "[KONFLIKT]",
                "Predydushchaya konfiguratsiya udalena (plugin budet ispolzovat znacheniya po umolchaniyu).",
                "Zapusk ustanovki...", "Oshibka: {0} ne nayden ryadom s ustanovshchikom.",
                "Udalen {0} konfliktnykh plaginov iz launch.ini.",
                "Kopirovanie plagina (AnyLink360.xex)...", "Kopirovanie Managera (zamena predydushchego)...",
                "Manager ustanovlen.", "Preduprezhdenie: ne udalos skopirovat Manager: {0}",
                "Preduprezhdenie: Manager ne nayden ryadom s ustanovshchikom.",
                "Kopirovanie assetov Aurora...", "Kopirovanie proshivki Bluetooth...",
                "Ustanovka zavershena. Perezagruzite konsol.", "Oshibka: {0}",
                "Preduprezhdenie: net svobodnogo slota (plugin1..plugin5 zanyaty). Dobavte vruchnuyu.",
                "AnyLink360.xex zaregistrirovan v slot plugin{0}.",
                "Vnimanie: {0} eto USB-fleshka (Removable).\nAnyLink 360 ne rabotayet s USB: konsol mozhet zavisnut.\nVam nuzhen vnutrenniy HDD (Hdd1:).",
                "Preduprezhdenie: {0} pokhozhe vneshniy disk.\nUstanovka na vneshniy/USB mozhet zavisnut.\nIspolzuyte vnutrenniy HDD (Hdd1:).",
                "{0} -> obnaruzhen vnutrenniy HDD (Fixed).\nVerno: syuda dolzhen ustanavlivatsya AnyLink 360.",
                "Vvedite IP Xbox.", "Vyberite disk.",
                "Naznacheniye {0} ne yavlyayetsya vnutrennim HDD.\n\nUstanovka na USB ili vneshniy disk mozhet zavisnut konsol.\n\nYesli u vas net vnutrennego HDD, vy ne smozhete ustanovit bezopasno.\n\nProdolzhit v lyubom sluchaye (na svoy risk)?",
                "Preduprezhdeniye", "Kopirovanie presetov EQ i AmpJack (xw.presets)...",
                "Skachat ofitsialnuyu proshivku Xbox Wireless Adapter for Windows ot Microsoft (optsionalno, nuzhen internet)",
                "Nuzhno tolko esli vy ispolzuyete USB-adapter Microsoft Xbox Wireless Adapter (02FE / 02E6).",
                "Zagruzka proshivki Xbox Wireless Adapter ot Microsoft ({0})...",
                "Proshivka Xbox Wireless Adapter ustanovlena ({0}).",
                "Preduprezhdeniye: ne udalos skachat proshivku Xbox Wireless Adapter ({0}): {1}",
                "Oshibka SHA256: polucheno {0}" },
            // PL
            new[] { "AnyLink 360 v3.0 - Instalator", "Wstecz", "Dalej >", "Zainstaluj", "Wyjdź",
                "Wybierz typ hacka swojej konsoli:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (lub BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "Instalator skopiuje właściwy wariant pluginu zgodnie z wyborem.",
                "Jak podłączony jest wewnętrzny dysk twardy Xbox 360?",
                "Dysk zamontowany na tym komputerze (USB/SATA)", "Przez FTP (sieć)",
                "Dane FTP (tylko jeśli wybierzesz FTP):", "IP Xbox:", "Użytkownik:", "Hasło:",
                "Wybierz slot DashLaunch dla AnyLink 360:",
                "Usuń konfliktujące pluginy (UsbdSecPatch / hiddriver / AmpJack xw,xa) ze WSZYSTKICH slotów",
                "Zielony = pusty | Czerwony = konflikt. Wybierz \"Auto\" dla pierwszego pustego slotu.",
                "Postęp instalacji:", "Pierwszy pusty slot (zalecane)", "(pusty)", "[KONFLIKT]",
                "Poprzednia konfiguracja usunięta (plugin użyje wartości domyślnych).",
                "Rozpoczynanie instalacji...", "Błąd: nie znaleziono {0} obok instalatora.",
                "Usunięto {0} konfliktujących pluginów z launch.ini.",
                "Kopiowanie pluginu (AnyLink360.xex)...", "Kopiowanie Managera (zastępowanie poprzedniego)...",
                "Manager zainstalowany.", "Ostrzeżenie: nie udało się skopiować Managera: {0}",
                "Ostrzeżenie: Manager nie znaleziony obok instalatora.",
                "Kopiowanie zasobów Aurora...", "Kopiowanie oprogramowania Bluetooth...",
                "Instalacja zakończona. Uruchom ponownie konsolę.", "Błąd: {0}",
                "Ostrzeżenie: brak wolnego slotu (plugin1..plugin5 zajęte). Dodaj ręcznie.",
                "AnyLink360.xex zarejestrowany w slocie plugin{0}.",
                "Uwaga: {0} to pamięć USB (Removable).\nAnyLink 360 nie działa z USB: konsola może się zawiesić.\nPotrzebujesz wewnętrznego HDD (Hdd1:).",
                "Ostrzeżenie: {0} wygląda na dysk zewnętrzny.\nInstalacja na zewnętrznym/USB może zawiesić konsolę.\nUżyj wewnętrznego HDD (Hdd1:).",
                "{0} -> wykryto wewnętrzny HDD (Fixed).\nPoprawnie: tutaj powinien być AnyLink 360.",
                "Wpisz IP Xbox.", "Wybierz dysk.",
                "Miejsce docelowe {0} nie jest wewnętrznym HDD.\n\nInstalacja na USB lub dysku zewnętrznym może zawiesić konsolę.\n\nJeśli nie masz wewnętrznego HDD, nie możesz zainstalować bezpiecznie.\n\nCzy chcesz kontynuować mimo to (na własne ryzyko)?",
                "Ostrzeżenie", "Kopiowanie presetów EQ i AmpJack (xw.presets)...",
                "Pobierz oficjalne oprogramowanie Xbox Wireless Adapter for Windows od Microsoft (opcjonalnie, wymaga internetu)",
                "Potrzebne tylko jesli uzywasz adaptera USB Microsoft Xbox Wireless Adapter (02FE / 02E6).",
                "Pobieranie oprogramowania Xbox Wireless Adapter od Microsoft ({0})...",
                "Oprogramowanie Xbox Wireless Adapter zainstalowane ({0}).",
                "Ostrzezenie: nie udalo sie pobrac oprogramowania Xbox Wireless Adapter ({0}): {1}",
                "Niezgodnosc SHA256: otrzymano {0}" },
            // DE
            new[] { "AnyLink 360 v3.0 - Installationsprogramm", "Zurück", "Weiter >", "Installieren", "Beenden",
                "Wählen Sie den Hack-Typ Ihrer Konsole:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (oder BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "Das Installationsprogramm kopiert die richtige Plugin-Variante.",
                "Wie ist die interne Festplatte der Xbox 360 angeschlossen?",
                "Laufwerk an diesem PC gemountet (USB/SATA)", "Über FTP (Netzwerk)",
                "FTP-Daten (nur bei FTP):", "Xbox-IP:", "Benutzer:", "Passwort:",
                "Wählen Sie den DashLaunch-Slot für AnyLink 360:",
                "Konflikt-Plugins (UsbdSecPatch / hiddriver / AmpJack xw,xa) aus ALLEN Slots entfernen",
                "Grün = leer | Rot = Konflikt. Wählen Sie \"Auto\" für den ersten leeren Slot.",
                "Installationsfortschritt:", "Erster leerer Slot (empfohlen)", "(leer)", "[KONFLIKT]",
                "Vorherige Konfiguration entfernt (das Plugin verwendet Standardwerte).",
                "Installation wird gestartet...", "Fehler: {0} nicht neben dem Installationsprogramm gefunden.",
                "{0} Konflikt-Plugin(s) aus launch.ini entfernt.",
                "Kopiere Plugin (AnyLink360.xex)...", "Kopiere Manager (ersetze den vorherigen)...",
                "Manager installiert.", "Warnung: Manager konnte nicht kopiert werden: {0}",
                "Warnung: Manager nicht neben dem Installationsprogramm gefunden.",
                "Kopiere Aurora-Assets...", "Kopiere Bluetooth-Firmware...",
                "Installation abgeschlossen. Starten Sie die Konsole neu.", "Fehler: {0}",
                "Warnung: kein freier Slot (plugin1..plugin5 belegt). Manuell hinzufügen.",
                "AnyLink360.xex im Slot plugin{0} registriert.",
                "Achtung: {0} ist ein USB-Stick (Removable).\nAnyLink 360 funktioniert nicht über USB: die Konsole kann abstürzen.\nSie benötigen die interne HDD (Hdd1:).",
                "Warnung: {0} sieht wie ein externes Laufwerk aus.\nInstallation auf extern/USB kann die Konsole abstürzen lassen.\nVerwenden Sie die interne HDD (Hdd1:).",
                "{0} -> interne HDD erkannt (Fixed).\nKorrekt: Hier sollte AnyLink 360 installiert werden.",
                "Geben Sie die Xbox-IP ein.", "Wählen Sie ein Laufwerk.",
                "Das Ziel {0} ist nicht die interne HDD.\n\nDie Installation auf USB oder externem Laufwerk kann die Konsole abstürzen lassen.\n\nWenn Sie keine interne HDD haben, können Sie nicht sicher installieren.\n\nMöchten Sie trotzdem fortfahren (auf eigenes Risiko)?",
                "Warnung", "Kopiere EQ- & AmpJack-Presets (xw.presets)...",
                "Offizielle Xbox Wireless Adapter for Windows Firmware von Microsoft herunterladen (optional, Internet erforderlich)",
                "Nur erforderlich, wenn Sie den Microsoft Xbox Wireless Adapter USB-Dongle (02FE / 02E6) verwenden.",
                "Lade Xbox Wireless Adapter Firmware von Microsoft herunter ({0})...",
                "Xbox Wireless Adapter Firmware installiert ({0}).",
                "Warnung: Xbox Wireless Adapter Firmware konnte nicht heruntergeladen werden ({0}): {1}",
                "SHA256-Pruefsummenfehler: erhalten {0}" }
        };

        private string T(int key) { return kTr[currentLang][key]; }
        private string Tf(int key, params object[] args) { return string.Format(T(key), args); }

        public InstallerForm()
        {
            Text = "AnyLink 360 v3.0 - Installer";
            Size = new Size(680, 520);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            BackColor = Bg;
            ForeColor = Color.White;
            Font = new Font("Segoe UI", 9.5f);
            baseDir = ResolvePayloadDir();

            BuildShell();
            BuildWelcomePage();
            BuildDestPage();
            BuildConflictPage();
            BuildInstallPage();
            ShowPage(0);
        }

        private string ResolvePayloadDir()
        {
            string exeDir = Path.GetDirectoryName(Environment.ProcessPath) ?? AppDomain.CurrentDomain.BaseDirectory;
            if (File.Exists(Path.Combine(exeDir, "AnyLink360_RGH.xex")) ||
                File.Exists(Path.Combine(exeDir, "AnyLink360_XeUnshackle.xex")))
            {
                return exeDir;
            }

            try
            {
                using (var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("AnyLink360.payload.zip"))
                {
                    if (stream != null)
                    {
                        string tmp = Path.Combine(Path.GetTempPath(), "AnyLink360_Setup_" + Process.GetCurrentProcess().Id);
                        if (Directory.Exists(tmp)) Directory.Delete(tmp, true);
                        Directory.CreateDirectory(tmp);
                        string fullTmp = Path.GetFullPath(tmp) + Path.DirectorySeparatorChar;
                        using (var zip = new ZipArchive(stream, ZipArchiveMode.Read))
                        {
                            foreach (var entry in zip.Entries)
                            {
                                if (string.IsNullOrEmpty(entry.Name)) continue;
                                string dst = Path.GetFullPath(Path.Combine(tmp, entry.FullName));
                                if (!dst.StartsWith(fullTmp, StringComparison.OrdinalIgnoreCase)) continue;
                                Directory.CreateDirectory(Path.GetDirectoryName(dst));
                                using (var es = entry.Open())
                                using (var fs = File.Create(dst))
                                    es.CopyTo(fs);
                            }
                        }
                        tempPayloadDir = tmp;
                        return tmp;
                    }
                }
            }
            catch { }
            return exeDir;
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            base.OnFormClosed(e);
            if (!string.IsNullOrEmpty(tempPayloadDir))
            {
                try { if (Directory.Exists(tempPayloadDir)) Directory.Delete(tempPayloadDir, true); } catch { }
            }
        }

        // ----------------------------------------------------------------
        // Shell: cabecera + botones Next/Back
        // ----------------------------------------------------------------
        private void BuildShell()
        {
            lblTitle = new Label
            {
                Text = T(0),
                Font = new Font("Segoe UI", 13f, FontStyle.Bold),
                ForeColor = Green,
                Location = new Point(24, 18),
                AutoSize = true
            };
            lblSub = new Label
            {
                ForeColor = Color.LightGray,
                Location = new Point(24, 46),
                Size = new Size(430, 40),
                AutoSize = false
            };
            cmbLang = new ComboBox
            {
                Location = new Point(520, 18),
                Width = 120,
                DropDownStyle = ComboBoxStyle.DropDownList,
                BackColor = Card,
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat
            };
            cmbLang.Items.AddRange(new object[] { "English", "Espanol", "Portugues", "Francais", "Russkiy", "Polski", "Deutsch" });
            cmbLang.SelectedIndex = 0;
            cmbLang.SelectedIndexChanged += (s, e) => { if (cmbLang.SelectedIndex >= 0) { currentLang = cmbLang.SelectedIndex; ApplyLanguage(); } };

            pnlContent = new Panel { Location = new Point(24, 92), Size = new Size(620, 320) };

            btnBack = MakeButton(T(1), new Point(24, 426), 110, Color.FromArgb(45, 52, 66), Color.White);
            btnBack.Click += (s, e) => ShowPage(currentPage - 1);
            btnNext = MakeButton(T(2), new Point(534, 426), 110, Green, Color.Black);
            btnNext.Click += (s, e) => OnNext();
            btnCancel = MakeButton(T(4), new Point(24, 462), 110, Color.FromArgb(60, 26, 26), Color.White);
            btnCancel.Click += (s, e) => Close();

            Controls.AddRange(new Control[] { lblTitle, lblSub, cmbLang, pnlContent, btnBack, btnNext, btnCancel });
        }

        private void ApplyLanguage()
        {
            Text = T(0);
            lblTitle.Text = T(0);
            btnBack.Text = T(1);
            btnNext.Text = currentPage == pages.Length - 1 ? T(3) : T(2);
            btnCancel.Text = T(4);

            // Actualizar textos sin reconstruir (conserva el estado del usuario).
            if (lblP1Title != null) lblP1Title.Text = T(5);
            if (lblP1Hint != null) lblP1Hint.Text = T(8);
            if (chkXboxWirelessFw != null) chkXboxWirelessFw.Text = T(46);
            if (lblP1FwHint != null) lblP1FwHint.Text = T(47);
            if (rbRgh != null) rbRgh.Text = T(6);
            if (rbXeu != null) rbXeu.Text = T(7);

            if (lblP2Title != null) lblP2Title.Text = T(9);
            if (lblP2FtpData != null) lblP2FtpData.Text = T(12);
            if (lblP2Ip != null) lblP2Ip.Text = T(13);
            if (lblP2User != null) lblP2User.Text = T(14);
            if (lblP2Pass != null) lblP2Pass.Text = T(15);
            if (rbDrive != null) rbDrive.Text = T(10);
            if (rbFtp != null) rbFtp.Text = T(11);

            if (lblP3Title != null) lblP3Title.Text = T(16);
            if (chkRemove != null) chkRemove.Text = T(17);
            if (lblConflictInfo != null) lblConflictInfo.Text = T(18);

            if (lblP4Title != null) lblP4Title.Text = T(19);

            // Refrescar la lista de slots si estamos en esa página (conservando la selección).
            if (currentPage == 2 && !string.IsNullOrEmpty(launchRaw))
            {
                int prev = selectedSlot;
                DetectConflicts();
                selectedSlot = prev;
                int selIdx = (prev < 0) ? 0 : prev;
                if (lvConflicts.Items.Count > selIdx)
                    lvConflicts.Items[selIdx].Selected = true;
            }
        }

        private Button MakeButton(string text, Point loc, int w, Color bg, Color fg)
        {
            return new Button
            {
                Text = text,
                Location = loc,
                Width = w,
                Height = 34,
                BackColor = bg,
                ForeColor = fg,
                FlatStyle = FlatStyle.Flat,
                Font = new Font("Segoe UI", 9.5f, FontStyle.Bold),
                Cursor = Cursors.Hand
            };
        }

        private void ShowPage(int idx)
        {
            currentPage = idx;
            pnlContent.Controls.Clear();
            Panel p = pages[idx];
            p.Location = Point.Empty;
            pnlContent.Controls.Add(p);
            btnBack.Visible = idx > 0;
            btnNext.Text = idx == pages.Length - 1 ? T(3) : T(2);
        }

        private Panel[] pages;

        private Panel WrapPage(Control[] controls)
        {
            var p = new Panel { Dock = DockStyle.Fill };
            p.Controls.AddRange(controls);
            return p;
        }

        // ----------------------------------------------------------------
        // Paso 1: tipo de hack
        // ----------------------------------------------------------------
        private void BuildWelcomePage()
        {
            lblP1Title = new Label
            {
                Text = T(5),
                Location = new Point(8, 10), AutoSize = true, Font = new Font("Segoe UI", 10.5f, FontStyle.Bold)
            };
            rbRgh = MakeRadio(T(6), new Point(16, 60));
            rbXeu = MakeRadio(T(7), new Point(16, 110));
            rbRgh.Checked = true;
            lblP1Hint = new Label
            {
                Text = T(8),
                Location = new Point(16, 170), AutoSize = true, ForeColor = Color.LightGray
            };
            chkXboxWirelessFw = new CheckBox
            {
                Text = T(46),
                Location = new Point(16, 212),
                Size = new Size(590, 38),
                AutoSize = false,
                Checked = false,
                ForeColor = Color.White
            };
            lblP1FwHint = new Label
            {
                Text = T(47),
                Location = new Point(36, 252),
                Size = new Size(570, 36),
                ForeColor = Color.LightGray
            };
            pages = new Panel[4];
            pages[0] = WrapPage(new Control[] { lblP1Title, rbRgh, rbXeu, lblP1Hint, chkXboxWirelessFw, lblP1FwHint });
        }

        private RadioButton MakeRadio(string text, Point loc)
        {
            return new RadioButton
            {
                Text = text,
                Location = loc,
                AutoSize = true,
                Font = new Font("Segoe UI", 10f),
                ForeColor = Color.White
            };
        }

        // ----------------------------------------------------------------
        // Paso 2: destino
        // ----------------------------------------------------------------
        private void BuildDestPage()
        {
            lblP2Title = new Label { Text = T(9), Location = new Point(8, 10), AutoSize = true, Font = new Font("Segoe UI", 10.5f, FontStyle.Bold) };
            rbDrive = MakeRadio(T(10), new Point(16, 55));
            rbFtp = MakeRadio(T(11), new Point(16, 95));
            rbDrive.Checked = true;

            cmbDrive = new ComboBox
            {
                Location = new Point(40, 130), Width = 180, DropDownStyle = ComboBoxStyle.DropDownList,
                BackColor = Card, ForeColor = Color.White, FlatStyle = FlatStyle.Flat
            };
            foreach (var d in DriveInfo.GetDrives())
            {
                if (d.IsReady) cmbDrive.Items.Add(d.Name + "  (" + d.DriveType + ")");
            }
            if (cmbDrive.Items.Count > 0) cmbDrive.SelectedIndex = 0;

            lblDriveInfo = new Label
            {
                Location = new Point(240, 132), Size = new Size(360, 80), ForeColor = Color.LightGray
            };
            cmbDrive.SelectedIndexChanged += (s, e) => UpdateDriveInfo();

            lblP2FtpData = new Label { Text = T(12), Location = new Point(16, 220), AutoSize = true };
            lblP2Ip = new Label { Text = T(13), Location = new Point(16, 250), AutoSize = true };
            txtIp = new TextBox { Location = new Point(90, 246), Width = 150, Text = "192.168.1.100" };
            lblP2User = new Label { Text = T(14), Location = new Point(256, 250), AutoSize = true };
            txtUser = new TextBox { Location = new Point(316, 246), Width = 100, Text = "xbox" };
            lblP2Pass = new Label { Text = T(15), Location = new Point(430, 250), AutoSize = true };
            txtPass = new TextBox { Location = new Point(470, 246), Width = 100, Text = "xbox", UseSystemPasswordChar = true };

            rbDrive.CheckedChanged += (s, e) => ToggleDest();
            rbFtp.CheckedChanged += (s, e) => ToggleDest();

            pages[1] = WrapPage(new Control[] { lblP2Title, rbDrive, rbFtp, cmbDrive, lblDriveInfo, lblP2FtpData, lblP2Ip, txtIp, lblP2User, txtUser, lblP2Pass, txtPass });
        }

        private void ToggleDest()
        {
            bool ftp = rbFtp.Checked;
            cmbDrive.Enabled = !ftp;
            lblDriveInfo.Enabled = !ftp;
            txtIp.Enabled = txtUser.Enabled = txtPass.Enabled = ftp;
            if (!ftp) UpdateDriveInfo();
        }

        private void UpdateDriveInfo()
        {
            if (cmbDrive.SelectedIndex < 0) return;
            string driveName = cmbDrive.SelectedItem.ToString().Substring(0, 2);
            var di = new DriveInfo(driveName);
            string cls = ClassifyDrive(di);
            if (cls == "usb")
            {
                lblDriveInfo.ForeColor = Red;
                lblDriveInfo.Text = Tf(38, driveName);
            }
            else if (cls == "external")
            {
                lblDriveInfo.ForeColor = Amber;
                lblDriveInfo.Text = Tf(39, driveName);
            }
            else
            {
                lblDriveInfo.ForeColor = Green;
                lblDriveInfo.Text = Tf(40, driveName);
            }
        }

        private string ClassifyDrive(DriveInfo di)
        {
            try
            {
                if (di.DriveType == DriveType.Removable) return "usb";
                // heuristica adicional por tamano/tipo
                return "hdd";
            }
            catch { return "unknown"; }
        }

        // ----------------------------------------------------------------
        // Paso 3: conflictos (se detectan al pulsar Siguiente)
        // ----------------------------------------------------------------
        private void BuildConflictPage()
        {
            lblP3Title = new Label { Text = T(16), Location = new Point(8, 10), AutoSize = true, Font = new Font("Segoe UI", 10.5f, FontStyle.Bold) };
            lvConflicts = new ListView
            {
                Location = new Point(8, 45), Size = new Size(600, 200), View = View.Details,
                FullRowSelect = true, GridLines = true, BackColor = Card, ForeColor = Color.White,
                HideSelection = false
            };
            lvConflicts.Columns.Add("Slot", 90);
            lvConflicts.Columns.Add(T(21), 500);
            lvConflicts.SelectedIndexChanged += (s, e) =>
            {
                if (lvConflicts.SelectedIndices.Count > 0)
                {
                    int idx = lvConflicts.SelectedIndices[0];
                    selectedSlot = (idx == 0) ? -1 : idx; // 0 -> auto; 1..5 -> plugin1..plugin5
                }
            };

            chkRemove = new CheckBox
            {
                Text = T(17),
                Location = new Point(8, 255), AutoSize = true, Checked = true,
                ForeColor = Color.White
            };
            lblConflictInfo = new Label
            {
                Text = T(18),
                Location = new Point(8, 285), Size = new Size(600, 40), ForeColor = Color.LightGray
            };
            pages[2] = WrapPage(new Control[] { lblP3Title, lvConflicts, chkRemove, lblConflictInfo });
        }

        private void DetectConflicts()
        {
            conflicts.Clear();
            lvConflicts.Items.Clear();

            // Fila 0: Auto
            var autoItem = new ListViewItem("Auto");
            autoItem.SubItems.Add(T(20));
            autoItem.BackColor = Color.FromArgb(16, 80, 40);
            lvConflicts.Items.Add(autoItem);

            string[] slotContent = new string[6]; // indice 1..5
            bool[] slotConflict = new bool[6];
            if (!string.IsNullOrEmpty(launchRaw))
            {
                foreach (var line in launchRaw.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries))
                {
                    var m = System.Text.RegularExpressions.Regex.Match(line, @"^\s*(plugin[1-5])\s*=\s*(\S.*)$", System.Text.RegularExpressions.RegexOptions.IgnoreCase);
                    if (!m.Success) continue;
                    string slotName = m.Groups[1].Value;
                    int slotNum = int.Parse(slotName.Substring(6));
                    string path = m.Groups[2].Value;
                    slotContent[slotNum] = path;
                    if (path.IndexOf("UsbdSecPatch.xex", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "UsbdSecPatch.xex"));
                    }
                    else if (path.IndexOf("hiddriver", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "hiddriver360"));
                    }
                    else if (Regex.IsMatch(path, @"(?:^|[\\/])xw\.xex(?:\s|$)", RegexOptions.IgnoreCase))
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "xw.xex (AmpJack)"));
                    }
                    else if (Regex.IsMatch(path, @"(?:^|[\\/])xa\.xex(?:\s|$)", RegexOptions.IgnoreCase))
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "xa.xex (AmpJack)"));
                    }
                    else if (path.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "BT360.xex (legacy)"));
                    }
                }
            }

            for (int i = 1; i <= 5; i++)
            {
                var it = new ListViewItem("plugin" + i);
                if (slotConflict[i])
                {
                    it.SubItems.Add(slotContent[i] + "   " + T(22));
                    it.BackColor = Color.FromArgb(200, 45, 45);
                    it.ForeColor = Color.White;
                    it.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
                }
                else if (string.IsNullOrEmpty(slotContent[i]))
                {
                    it.SubItems.Add(T(21));
                    it.BackColor = Color.FromArgb(16, 60, 40);
                }
                else
                {
                    it.SubItems.Add(slotContent[i]);
                }
                lvConflicts.Items.Add(it);
            }

            lvConflicts.Items[0].Selected = true;
            selectedSlot = -1;
        }

        // ----------------------------------------------------------------
        // Paso 4: instalacion
        // ----------------------------------------------------------------
        private void BuildInstallPage()
        {
            lblP4Title = new Label { Text = T(19), Location = new Point(8, 10), AutoSize = true, Font = new Font("Segoe UI", 10.5f, FontStyle.Bold) };
            progress = new ProgressBar { Location = new Point(8, 45), Width = 600, Height = 26, Minimum = 0, Maximum = 100, Style = ProgressBarStyle.Continuous };
            txtLog = new TextBox
            {
                Location = new Point(8, 86),
                Size = new Size(600, 218),
                Multiline = true,
                ReadOnly = true,
                ScrollBars = ScrollBars.Vertical,
                BackColor = Card,
                ForeColor = Color.LightGray,
                BorderStyle = BorderStyle.FixedSingle,
                Font = new Font("Consolas", 9f)
            };
            pages[3] = WrapPage(new Control[] { lblP4Title, progress, txtLog });
        }

        // ----------------------------------------------------------------
        // Navegacion
        // ----------------------------------------------------------------
        private void OnNext()
        {
            if (currentPage == 0) { ShowPage(1); return; }
            if (currentPage == 1)
            {
                useFtp = rbFtp.Checked;
                if (useFtp)
                {
                    ftpHost = txtIp.Text.Trim();
                    ftpUser = txtUser.Text.Trim();
                    ftpPass = txtPass.Text;
                    if (string.IsNullOrEmpty(ftpHost)) { MessageBox.Show(T(41)); return; }
                }
                else
                {
                    if (cmbDrive.SelectedIndex < 0) { MessageBox.Show(T(42)); return; }
                    string driveName = cmbDrive.SelectedItem.ToString().Substring(0, 2);
                    var di = new DriveInfo(driveName);
                    string cls = ClassifyDrive(di);
                    if (cls == "usb" || cls == "external")
                    {
                        var r = MessageBox.Show(
                            Tf(43, driveName),
                            T(44), MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                        if (r != DialogResult.Yes) return;
                    }
                    driveRoot = driveName + "\\";
                }
                // Leer launch.ini
                ReadLaunchIni();
                DetectConflicts();
                ShowPage(2);
                return;
            }
            if (currentPage == 2) { ShowPage(3); RunInstall(); return; }
            if (currentPage == 3)
            {
                if (progress.Value >= 100) Close();
                else RunInstall();
            }
        }

        private void ReadLaunchIni()
        {
            launchRaw = "";
            launchFtpPath = "/Hdd1/launch.ini";
            if (useFtp)
            {
                foreach (var root in new[] { "/Hdd1", "/Usb0", "/Usb1", "/IntMu" })
                {
                    try
                    {
                        var data = FtpDownload(root + "/launch.ini");
                        launchRaw = System.Text.Encoding.UTF8.GetString(data);
                        if (launchRaw.StartsWith("\uFEFF")) launchRaw = launchRaw.Substring(1);
                        launchFtpPath = root + "/launch.ini";
                        break;
                    }
                    catch { }
                }
            }
            else
            {
                string p = Path.Combine(driveRoot, "launch.ini");
                if (File.Exists(p)) launchRaw = File.ReadAllText(p);
            }
        }

        // ----------------------------------------------------------------
        // Instalacion real
        // ----------------------------------------------------------------
        private void RunInstall()
        {
            btnBack.Enabled = false;
            btnNext.Enabled = false;
            btnCancel.Enabled = false;
            progress.Value = 0;
            if (txtLog != null) txtLog.Clear();
            try
            {
                // SIEMPRE limpiar la configuracion anterior (config/remap/kbm/log)
                // para que el plugin arranque con valores por defecto y no arrastre
                // ajustes que causan fallos (mandos no detectados, bloqueos, etc.).
                // Sin pedir confirmacion.
                CleanOldInstallation();
                Log(T(23));
                SetProgress(10);

                Log(T(24));
                string xex = rbRgh.Checked
                    ? Path.Combine(baseDir, "AnyLink360_RGH.xex")
                    : Path.Combine(baseDir, "AnyLink360_XeUnshackle.xex");
                if (!File.Exists(xex)) { Log(Tf(25, Path.GetFileName(xex))); return; }

                // Carpetas base (incluye nxeart + aurora_assets dentro del Manager para cualquier dash)
                string[] dirs = {
                    "Apps", "Apps/AnyLink 360 Manager", "Apps/AnyLink 360 Manager/aurora_assets",
                    "Apps/AnyLink 360", "Apps/AnyLink 360/firmware"
                };
                foreach (var d in dirs) { EnsureDir(d); }
                SetProgress(18);

                // Quitar conflictos
                if (chkRemove.Checked && conflicts.Count > 0)
                {
                    RemoveConflicts();
                    Log(Tf(26, conflicts.Count));
                }

                // Plugin
                Log(T(27));
                PutFile(xex, "AnyLink360.xex");
                SetProgress(30);

                // Manager (default.xex + nxeart universal + aurora_assets locales)
                string mgrDirLocal = Path.Combine(baseDir, "Apps", "AnyLink 360 Manager");
                string mgr = Path.Combine(mgrDirLocal, "default.xex");
                if (File.Exists(mgr))
                {
                    Log(T(28));
                    try
                    {
                        PutFile(mgr, "Apps/AnyLink 360 Manager/default.xex");
                        string nxeartSrc = Path.Combine(mgrDirLocal, "nxeart");
                        if (!File.Exists(nxeartSrc))
                            nxeartSrc = Path.Combine(baseDir, "aurora_assets", "nxeart");
                        if (File.Exists(nxeartSrc))
                            PutFile(nxeartSrc, "Apps/AnyLink 360 Manager/nxeart");
                        Log(T(29));
                    }
                    catch (Exception ex)
                    {
                        Log(Tf(30, ex.Message));
                    }
                }
                else
                {
                    Log(T(31));
                }
                SetProgress(45);

                // Aurora assets dentro del Manager + carpetas existentes FFFF3601_* de Aurora
                string assetSrcDir = null;
                string[] assetCandidates = {
                    Path.Combine(mgrDirLocal, "aurora_assets"),
                    Path.Combine(baseDir, "aurora_assets"),
                    Path.Combine(baseDir, "Aurora", "Data", "GameData", "FFFF3601_00000000")
                };
                foreach (var cand in assetCandidates)
                {
                    if (File.Exists(Path.Combine(cand, "GCFFFF3601.asset")))
                    {
                        assetSrcDir = cand;
                        break;
                    }
                }
                if (assetSrcDir != null)
                {
                    Log(T(32));
                    foreach (var fn in new[] { "GCFFFF3601.asset", "BKFFFF3601.asset", "GLFFFF3601.asset" })
                    {
                        string fp = Path.Combine(assetSrcDir, fn);
                        if (File.Exists(fp))
                            PutFile(fp, "Apps/AnyLink 360 Manager/aurora_assets/" + fn);
                    }
                    InstallAuroraGameDataAssets(assetSrcDir);
                }
                SetProgress(60);

                // Presets EQ & AmpJack (xw.presets)
                string presets = Path.Combine(baseDir, "Apps", "AnyLink 360", "xw.presets");
                if (File.Exists(presets))
                {
                    Log(T(45));
                    PutFile(presets, "Apps/AnyLink 360/xw.presets");
                }
                SetProgress(72);

                // Firmware
                string fw = Path.Combine(baseDir, "firmware");
                if (Directory.Exists(fw))
                {
                    Log(T(33));
                    foreach (var f in Directory.GetFiles(fw))
                    {
                        PutFile(f, "Apps/AnyLink 360/firmware/" + Path.GetFileName(f));
                    }
                }
                SetProgress(84);

                // Optional Xbox Wireless Adapter firmware downloaded directly from Microsoft
                if (chkXboxWirelessFw != null && chkXboxWirelessFw.Checked)
                {
                    InstallXboxWirelessFirmware();
                }
                SetProgress(92);

                // launch.ini
                RegisterPlugin();
                Log(T(34));
                SetProgress(100);
                btnNext.Text = T(4);
            }
            catch (Exception ex)
            {
                Log(Tf(35, ex.Message));
            }
            finally
            {
                btnBack.Enabled = true;
                btnNext.Enabled = true;
                btnCancel.Enabled = true;
            }
        }

        private void RemoveConflicts()
        {
            var keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                if (l.IndexOf("UsbdSecPatch.xex", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    l.IndexOf("hiddriver", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    l.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    Regex.IsMatch(l, @"(?:^|[\\/= \t])xw\.xex(?:\s|$)", RegexOptions.IgnoreCase) ||
                    Regex.IsMatch(l, @"(?:^|[\\/= \t])xa\.xex(?:\s|$)", RegexOptions.IgnoreCase)) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());
        }

        private void RegisterPlugin()
        {
            // 1. Quitar CUALQUIER entrada existente de AnyLink360 o BT360.xex (en
            //    cualquier slot o ruta) para evitar duplicados al reinstalar.
            var keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                if (l.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    l.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());

            // 2. Slot objetivo: -1 = auto (primer vacio), 1..5 = manual.
            int target = selectedSlot;
            if (target <= 0)
            {
                for (int i = 1; i <= 5; i++)
                {
                    if (!System.Text.RegularExpressions.Regex.IsMatch(launchRaw, @"(?i)^\s*plugin" + i + @"\s*=")) { target = i; break; }
                }
            }
            if (target <= 0 || target > 5)
            {
                Log(T(36));
                PutLaunchIni(launchRaw);
                return;
            }

            // 3. Quitar la linea existente del slot elegido (si hay otro plugin).
            keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                if (System.Text.RegularExpressions.Regex.IsMatch(l, @"(?i)^\s*plugin" + target + @"\s*=")) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());

            // 4. Insertar la nueva linea.
            string newLine = "plugin" + target + " = Hdd:\\AnyLink360.xex";
            if (string.IsNullOrEmpty(launchRaw.Trim()))
            {
                launchRaw = "[Plugins]\r\n" + newLine + "\r\n";
            }
            else if (System.Text.RegularExpressions.Regex.IsMatch(launchRaw, @"(?m)^\[Plugins\]"))
            {
                launchRaw = System.Text.RegularExpressions.Regex.Replace(launchRaw, @"(?m)^(\[Plugins\])", "$1\r\n" + newLine);
            }
            else
            {
                launchRaw = "[Plugins]\r\n" + newLine + "\r\n" + launchRaw;
            }
            Log(Tf(37, target));
            PutLaunchIni(launchRaw);
        }

        private void InstallXboxWirelessFirmware()
        {
            var specs = new[]
            {
                Tuple.Create(
                    "xone_dongle_02fe.bin",
                    "FW_ACC_00U.bin",
                    "48084D9FA53B9BB04358F3BB127B7495DC8F7BB0B3CA1437BD24EF2B6EABDF66",
                    "https://catalog.s.download.windowsupdate.com/c/msdownload/update/driver/drvs/2017/07/1cd6a87c-623f-4407-a52d-c31be49e925c_e19f60808bdcbfbd3c3df6be3e71ffc52e43261e.cab"
                ),
                Tuple.Create(
                    "xone_dongle_02e6.bin",
                    "FW_ACC_00U.bin",
                    "080CE4091E53A4EF3E5FE29939F51FD91F46D6A88BE6D67EB6E99A5723B3A223",
                    "https://catalog.s.download.windowsupdate.com/d/msdownload/update/driver/drvs/2017/03/2ea9591b-f751-442c-80ce-8f4692cdc67b_6b555a3a288153cf04aec6e03cba360afe2fce34.cab"
                )
            };

            string tmp = Path.Combine(Path.GetTempPath(), "AnyLink360_XAdapter_" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(tmp);
            try
            {
                using (var http = new HttpClient { Timeout = TimeSpan.FromSeconds(30) })
                {
                    foreach (var spec in specs)
                    {
                        string outName = spec.Item1;
                        string cabEntry = spec.Item2;
                        string expectedHash = spec.Item3;
                        string url = spec.Item4;
                        try
                        {
                            Log(Tf(48, outName));
                            string cabPath = Path.Combine(tmp, outName + ".cab");
                            string extractDir = Path.Combine(tmp, outName + "_dir");
                            Directory.CreateDirectory(extractDir);

                            byte[] cabBytes = http.GetByteArrayAsync(url).GetAwaiter().GetResult();
                            File.WriteAllBytes(cabPath, cabBytes);

                            string extractedPath = Path.Combine(extractDir, cabEntry);
                            string sys32 = Environment.GetFolderPath(Environment.SpecialFolder.System);
                            string tarExe = Path.Combine(sys32, "tar.exe");
                            bool extracted = false;

                            if (File.Exists(tarExe))
                            {
                                var psiTar = new ProcessStartInfo
                                {
                                    FileName = tarExe,
                                    Arguments = "-xf \"" + cabPath + "\" -C \"" + extractDir + "\" " + cabEntry,
                                    CreateNoWindow = true,
                                    UseShellExecute = false
                                };
                                using (var proc = Process.Start(psiTar))
                                {
                                    proc.WaitForExit();
                                    extracted = (proc.ExitCode == 0 && File.Exists(extractedPath));
                                }
                            }

                            if (!extracted)
                            {
                                string expandExe = Path.Combine(sys32, "expand.exe");
                                var psiExp = new ProcessStartInfo
                                {
                                    FileName = expandExe,
                                    Arguments = "\"" + cabPath + "\" -F:" + cabEntry + " \"" + extractDir + "\"",
                                    CreateNoWindow = true,
                                    UseShellExecute = false
                                };
                                using (var proc = Process.Start(psiExp))
                                {
                                    proc.WaitForExit();
                                    extracted = (proc.ExitCode == 0 && File.Exists(extractedPath));
                                }
                            }

                            if (!extracted)
                                throw new Exception("Could not extract " + cabEntry + " from CAB");

                            string gotHash;
                            using (var sha = SHA256.Create())
                            using (var fs = File.OpenRead(extractedPath))
                            {
                                gotHash = BitConverter.ToString(sha.ComputeHash(fs)).Replace("-", "");
                            }
                            if (!string.Equals(gotHash, expectedHash, StringComparison.OrdinalIgnoreCase))
                                throw new Exception(Tf(51, gotHash));

                            PutFile(extractedPath, "Apps/AnyLink 360/firmware/" + outName);
                            Log(Tf(49, outName));
                        }
                        catch (Exception ex)
                        {
                            Log(Tf(50, outName, ex.Message));
                        }
                    }
                }
            }
            finally
            {
                try { if (Directory.Exists(tmp)) Directory.Delete(tmp, true); } catch { }
            }
        }

        // ----------------------------------------------------------------
        // Deteccion y limpieza de instalacion anterior
        // ----------------------------------------------------------------
        private List<string> DetectOldInstallation()
        {
            var found = new List<string>();
            if (useFtp)
            {
                if (!string.IsNullOrEmpty(launchRaw) && launchRaw.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0)
                    found.Add("launch.ini (ya registraba AnyLink360.xex)");
                return found;
            }
            if (File.Exists(Path.Combine(driveRoot, "AnyLink360.xex")))
                found.Add("AnyLink360.xex (plugin anterior)");
            if (Directory.Exists(Path.Combine(driveRoot, "Apps", "AnyLink 360 Manager")))
                found.Add("Apps\\AnyLink 360 Manager (Manager anterior)");
            string cfgDir = Path.Combine(driveRoot, "Apps", "AnyLink 360");
            if (Directory.Exists(cfgDir))
            {
                foreach (var f in new[] { "config.ini", "remap.ini", "kbm.ini", "AnyLink360.log" })
                    if (File.Exists(Path.Combine(cfgDir, f))) found.Add("Apps\\AnyLink 360\\" + f);
            }
            return found;
        }

        private void CleanOldInstallation()
        {
            // Limpieza completa de cualquier rastro de versiones anteriores (v1.x, v2.x, BT360)
            // para asegurar una instalacion limpia y compatibilidad total en disco o FTP.
            string[] oldPlugins = {
                "AnyLink360.xex", "Plugins/AnyLink360.xex",
                "AnyLink360_RGH.xex", "AnyLink360_RGH_JTAG.xex", "AnyLink360_XeUnshackle.xex",
                "Plugins/AnyLink360_RGH.xex", "Plugins/AnyLink360_RGH_JTAG.xex", "Plugins/AnyLink360_XeUnshackle.xex",
                "BT360.xex", "Plugins/BT360.xex"
            };
            string[] cfgFiles = {
                "config.ini", "remap.ini", "kbm.ini", "title_gate.ini", "title_seen.ini",
                "xw.ini", "xw.presets", "AnyLink360.log", "manager.log", "bt360.ini", "bt360.log"
            };
            string[] mgrFiles = {
                "default.xex", "nxeart", "manager.log",
                "aurora_assets/GCFFFF3601.asset", "aurora_assets/BKFFFF3601.asset", "aurora_assets/GLFFFF3601.asset"
            };

            if (useFtp)
            {
                foreach (var p in oldPlugins) { try { FtpDeleteFile(ftpRootPath + "/" + p); } catch { } }
                foreach (var f in cfgFiles) { try { FtpDeleteFile(ftpRootPath + "/Apps/AnyLink 360/" + f); } catch { } }
                foreach (var m in mgrFiles) { try { FtpDeleteFile(ftpRootPath + "/Apps/AnyLink 360 Manager/" + m); } catch { } }
                try { FtpDeleteFile(ftpRootPath + "/Apps/BT360 Manager/default.xex"); } catch { }
                try { FtpDeleteFile(ftpRootPath + "/Apps/BT360/bt360.ini"); } catch { }
                try { FtpDeleteFile(ftpRootPath + "/Apps/BT360/bt360.log"); } catch { }
            }
            else
            {
                foreach (var p in oldPlugins)
                {
                    string fp = Path.Combine(driveRoot, p.Replace('/', '\\'));
                    try { if (File.Exists(fp)) File.Delete(fp); } catch { }
                }
                string cfgDir = Path.Combine(driveRoot, "Apps", "AnyLink 360");
                foreach (var f in cfgFiles)
                {
                    string fp = Path.Combine(cfgDir, f);
                    try { if (File.Exists(fp)) File.Delete(fp); } catch { }
                }
                string mgrDir = Path.Combine(driveRoot, "Apps", "AnyLink 360 Manager");
                foreach (var m in mgrFiles)
                {
                    string fp = Path.Combine(mgrDir, m.Replace('/', '\\'));
                    try { if (File.Exists(fp)) File.Delete(fp); } catch { }
                }
                foreach (var legacyDir in new[] { "BT360", "BT360 Manager" })
                {
                    string dp = Path.Combine(driveRoot, "Apps", legacyDir);
                    try { if (Directory.Exists(dp)) Directory.Delete(dp, true); } catch { }
                }
            }
        }

        // ----------------------------------------------------------------
        // Helpers de copia (disco vs FTP)
        // ----------------------------------------------------------------
        private void EnsureDir(string rel)
        {
            if (useFtp)
            {
                try { FtpCommand(ftpRootPath + "/" + rel, WebRequestMethods.Ftp.MakeDirectory); } catch { }
            }
            else
            {
                string p = Path.Combine(driveRoot, rel.Replace('/', '\\'));
                if (!Directory.Exists(p)) Directory.CreateDirectory(p);
            }
        }

        private void PutFile(string localPath, string rel)
        {
            if (useFtp)
            {
                var bytes = File.ReadAllBytes(localPath);
                FtpUpload(ftpRootPath + "/" + rel, bytes);
            }
            else
            {
                string dst = Path.Combine(driveRoot, rel.Replace('/', '\\'));
                Directory.CreateDirectory(Path.GetDirectoryName(dst));
                if (File.Exists(dst))
                {
                    var fi = new FileInfo(dst);
                    if (fi.IsReadOnly) fi.IsReadOnly = false;
                }
                File.Copy(localPath, dst, true);
            }
        }

        private void PutText(string rel, string text)
        {
            if (useFtp)
            {
                FtpUpload(ftpRootPath + "/" + rel, System.Text.Encoding.UTF8.GetBytes(text));
            }
            else
            {
                File.WriteAllText(Path.Combine(driveRoot, rel.Replace('/', '\\')), text);
            }
        }

        private void PutLaunchIni(string text)
        {
            if (useFtp)
            {
                FtpUpload(launchFtpPath, new System.Text.UTF8Encoding(false).GetBytes(text));
            }
            else
            {
                File.WriteAllText(Path.Combine(driveRoot, "launch.ini"), text, new System.Text.UTF8Encoding(false));
            }
        }

        private FtpWebRequest MakeFtp(string path, string method)
        {
#pragma warning disable SYSLIB0014
            var req = (FtpWebRequest)WebRequest.Create("ftp://" + ftpHost + path);
#pragma warning restore SYSLIB0014
            req.Credentials = new NetworkCredential(ftpUser, ftpPass);
            req.Method = method;
            req.UseBinary = true;
            req.UsePassive = true;
            req.KeepAlive = false;
            req.Proxy = null;
            req.Timeout = 15000;
            req.ReadWriteTimeout = 15000;
            return req;
        }

        private void FtpUpload(string path, byte[] data)
        {
            var req = MakeFtp(path, WebRequestMethods.Ftp.UploadFile);
            req.ContentLength = data.Length;
            using (var s = req.GetRequestStream()) s.Write(data, 0, data.Length);
            using (var r = (FtpWebResponse)req.GetResponse()) { }
        }

        private byte[] FtpDownload(string path)
        {
            var req = MakeFtp(path, WebRequestMethods.Ftp.DownloadFile);
            using (var resp = (FtpWebResponse)req.GetResponse())
            using (var ms = new MemoryStream())
            {
                resp.GetResponseStream().CopyTo(ms);
                return ms.ToArray();
            }
        }

        private void InstallAuroraGameDataAssets(string assetSrcDir)
        {
            var roots = new List<string>();
            Action<string> addRoot = (cand) =>
            {
                if (string.IsNullOrWhiteSpace(cand)) return;
                string n = cand.Trim().Replace('\\', '/').Trim('/');
                if (n.Length == 0) return;
                if (!roots.Any(x => string.Equals(x, n, StringComparison.OrdinalIgnoreCase)))
                    roots.Add(n);
            };

            if (!string.IsNullOrEmpty(launchRaw))
            {
                foreach (var rawLine in launchRaw.Split('\n'))
                {
                    var m = Regex.Match(rawLine.TrimEnd('\r'), @"^\s*(?:Default|BUT_[A-Za-z0-9_]+)\s*=\s*(.+)$", RegexOptions.IgnoreCase);
                    if (!m.Success) continue;
                    string val = m.Groups[1].Value.Trim();
                    int idx = val.IndexOf("Aurora.xex", StringComparison.OrdinalIgnoreCase);
                    if (idx < 0) continue;
                    string prefix = val.Substring(0, idx).Replace('\\', '/');
                    if (prefix.IndexOf(':') >= 0 &&
                        !prefix.StartsWith("Hdd:", StringComparison.OrdinalIgnoreCase) &&
                        !prefix.StartsWith("Hdd1:", StringComparison.OrdinalIgnoreCase))
                    {
                        continue;
                    }
                    prefix = Regex.Replace(prefix, @"^(?:Hdd1?:)", "", RegexOptions.IgnoreCase).Trim('/');
                    addRoot(prefix);
                }
            }

            foreach (var fb in new[] { "AuroraLaunch", "Aurora", "Apps/Aurora", "Dashboard/Aurora", "Aurora 0.7b", "Aurora 0.7b.2" })
                addRoot(fb);

            string[] assets = { "GCFFFF3601.asset", "BKFFFF3601.asset", "GLFFFF3601.asset" };
            foreach (var auroraRel in roots)
            {
                string gdRel = auroraRel + "/Data/GameData";
                if (useFtp)
                {
                    foreach (var entry in FtpListNames(ftpRootPath + "/" + gdRel + "/"))
                    {
                        if (!entry.StartsWith("FFFF3601_", StringComparison.OrdinalIgnoreCase)) continue;
                        foreach (var fn in assets)
                        {
                            string fp = Path.Combine(assetSrcDir, fn);
                            if (File.Exists(fp))
                                PutFile(fp, gdRel + "/" + entry + "/" + fn);
                        }
                    }
                }
                else
                {
                    string gdDir = Path.Combine(driveRoot, gdRel.Replace('/', '\\'));
                    if (!Directory.Exists(gdDir)) continue;
                    foreach (var sub in Directory.GetDirectories(gdDir, "FFFF3601_*"))
                    {
                        string folderName = Path.GetFileName(sub);
                        foreach (var fn in assets)
                        {
                            string fp = Path.Combine(assetSrcDir, fn);
                            if (File.Exists(fp))
                                PutFile(fp, gdRel + "/" + folderName + "/" + fn);
                        }
                    }
                }
            }
        }

        private List<string> FtpListNames(string dirPath)
        {
            var names = new List<string>();
            try
            {
                var req = MakeFtp(dirPath, WebRequestMethods.Ftp.ListDirectory);
                using (var resp = (FtpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream()))
                {
                    string line;
                    while ((line = sr.ReadLine()) != null)
                    {
                        string clean = line.Trim().TrimEnd('/').Replace('\\', '/');
                        int slash = clean.LastIndexOf('/');
                        if (slash >= 0) clean = clean.Substring(slash + 1);
                        if (clean.Length == 0 || clean == "." || clean == "..") continue;
                        names.Add(clean);
                    }
                }
            }
            catch { }
            return names;
        }

        private void FtpCommand(string path, string method)
        {
            var req = MakeFtp(path, method);
            using (var r = (FtpWebResponse)req.GetResponse()) { }
        }

        private void FtpDeleteFile(string path)
        {
            var req = MakeFtp(path, WebRequestMethods.Ftp.DeleteFile);
            try { using (var r = (FtpWebResponse)req.GetResponse()) { } } catch { }
        }

        private void SetProgress(int value)
        {
            if (progress == null) return;
            progress.Value = Math.Max(0, Math.Min(100, value));
            Application.DoEvents();
        }

        private void Log(string text)
        {
            if (txtLog != null)
            {
                if (txtLog.TextLength > 0) txtLog.AppendText("\r\n");
                txtLog.AppendText(text);
            }
            Application.DoEvents();
        }

        [STAThread]
        public static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new InstallerForm());
        }
    }
}
