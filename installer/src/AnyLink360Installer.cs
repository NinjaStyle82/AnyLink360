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
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Microsoft.Win32;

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
        private RadioButton rbRgh, rbXeu, rbPP;
        private CheckBox chkXboxWirelessFw;
        private Label lblP1FwHint;
        private Button btnBtFwTool;
        private Label lblP1BtFwStatus;
        private CheckBox chkBtFwOnly;
        // Origen de los archivos: ultima release de GitHub o archivos locales integrados
        private RadioButton rbSrcGitHub, rbSrcLocal;
        private Label lblSource, lblSourceHint;
        private readonly Dictionary<string, byte[]> customBtFirmwares = new Dictionary<string, byte[]>(StringComparer.OrdinalIgnoreCase);
        // Paso 2: destino
        private RadioButton rbDrive, rbFtp;
        private ComboBox cmbDrive;
        private Label lblDriveInfo;
        private TextBox txtIp, txtUser, txtPass;
        // Paso 3: conflictos
        private ListView lvConflicts;
        private CheckBox chkRemove;
        private Label lblConflictInfo;
        private Label lblLaunchSource;
        // Paso 4: instalacion
        private ProgressBar progress;
        private TextBox txtLog;
        // Etiquetas traducibles (para poder actualizar su texto al cambiar idioma)
        private Label lblP1Title, lblP1Hint;
        private Label lblP2Title, lblP2FtpData, lblP2Ip, lblP2User, lblP2Pass;
        private Label lblP3Title, lblP4Title;

        private string baseDir;
        private string tempPayloadDir;
        private string githubTempDir;
        private bool isInstalling = false;
        private bool useFtp;
        private bool ftpUsePassive = true;
        private string driveRoot = "";
        private string ftpHost = "", ftpUser = "xbox", ftpPass = "xbox";
        private string launchRaw = "";
        private string launchBackupRaw = "";
        private sealed class PploaderIniTarget
        {
            public bool IsFtp;
            public string Path = "";
            public string Raw = "";
            public string UpdatedRaw = "";
            public bool Existed;
            public int Slot;
        }
        private readonly List<PploaderIniTarget> ppIniTargets = new List<PploaderIniTarget>();
        private string lastLaunchStatus = "";
        private bool launchIniFound = false;
        private bool launchIniDownloadError = false;
        private List<string> ftpDiscoveredRoots = new List<string>();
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
            new[] { "AnyLink 360 v4.1 - Installer", "Back", "Next >", "Install", "Exit",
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
                "SHA256 checksum mismatch: got {0}",
                "Bluetooth Dongle Firmware Tool (PC Extract / Internet Download)...",
                "Optional: use only if your Bluetooth dongle is not working with the built-in firmware.",
                "Queued custom BT firmware: {0} ({1} file(s))",
                "Installing custom Bluetooth dongle firmware ({0})...",
                "launch.ini saved to {0}.",
                "WARNING: could not write {0} over FTP; saved to /Hdd1/launch.ini instead. On ABadAvatar, save launch.ini to Usb0: in DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANT for ABadAvatar + XeUnshackle:\n\nAnyLink360.xex and the Manager were installed to the internal hard drive (Hdd1:), which is correct.\n\nHowever, ABadAvatar reads launch.ini from your EXPLOIT USB DRIVE (Usb0:), NOT from Hdd1:.\n\nPlease make sure launch.ini (with plugin1 = Hdd:\\AnyLink360.xex) is saved on Usb0:\\launch.ini (in DashLaunch: press RB, select Usb0:, and press X to save) before rebooting.",
                "Firmware-only upload (do NOT modify launch.ini or existing settings)",
                "Firmware-only mode: preserving launch.ini, plugin, and existing settings untouched.",
                "Firmware upload complete! Existing launch.ini and Aurora settings were NOT modified.",
                "WARNING: existing launch.ini could not be downloaded cleanly over FTP; skipped overwriting it so Aurora boot stays safe.",
                "No launch.ini existed on disk; detected Aurora at {0} and preserved Default = {0}.",
                "Install files source (online / local):",
                "Latest version from GitHub (recommended)",
                "Local files included in this installer (offline)",
                "GitHub downloads the newest plugin and Manager and verifies SHA256. If there is no connection, the local files are used. Local uses the files included in this installer without internet." },
            // ES
            new[] { "AnyLink 360 v4.1 - Instalador", "Atras", "Siguiente >", "Instalar", "Salir",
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
                "Error de verificacion SHA256: obtenido {0}",
                "Firmware de dongle Bluetooth (Extraer del PC / Descargar de Internet)...",
                "Opcional: usalo solo si tu dongle Bluetooth no funciona con el firmware incluido.",
                "Firmware BT personalizado listo: {0} ({1} archivo(s))",
                "Instalando firmware personalizado de dongle Bluetooth ({0})...",
                "launch.ini guardado en {0}.",
                "AVISO: no se pudo escribir {0} por FTP; se guardo en /Hdd1/launch.ini. En ABadAvatar, guarda launch.ini en Usb0: dentro de DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANTE para ABadAvatar + XeUnshackle:\n\nAnyLink360.xex y el Manager se instalaron en el disco duro interno (Hdd1:), lo cual es correcto.\n\nSin embargo, ABadAvatar lee launch.ini desde tu MEMORIA USB DEL EXPLOIT (Usb0:), NO desde Hdd1:.\n\nAsegurate de guardar launch.ini (con plugin1 = Hdd:\\AnyLink360.xex) en Usb0:\\launch.ini (en DashLaunch: pulsa RB, elige Usb0: y pulsa X para guardar) antes de reiniciar.",
                "Solo subir firmware (NO modificar launch.ini ni la configuracion actual)",
                "Modo solo firmware: conservando launch.ini, plugin y ajustes actuales intactos.",
                "Firmware subido! launch.ini y tu configuracion de Aurora NO fueron modificados.",
                "AVISO: no se pudo leer el launch.ini existente por FTP; se omitio sobrescribirlo para proteger tu arranque en Aurora.",
                "No existia launch.ini; se detecto Aurora en {0} y se guardo Default = {0}.",
                "Origen de los archivos (online / local):",
                "Ultima version de GitHub (recomendado)",
                "Archivos locales incluidos en el instalador (sin conexion)",
                "GitHub descarga el plugin y el Manager mas recientes y verifica su SHA256. Si no hay conexion, se usan los archivos locales. Local usa los archivos incluidos en este instalador sin internet." },
            // PT
            new[] { "AnyLink 360 v4.1 - Instalador", "Voltar", "Avancar >", "Instalar", "Sair",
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
                "Erro de verificacao SHA256: obtido {0}",
                "Firmware de dongle Bluetooth (Extrair do PC / Baixar da Internet)...",
                "Opcional: use apenas se seu dongle Bluetooth nao funcionar com o firmware integrado.",
                "Firmware BT personalizado pronto: {0} ({1} arquivo(s))",
                "Instalando firmware personalizado de dongle Bluetooth ({0})...",
                "launch.ini salvo em {0}.",
                "AVISO: nao foi possivel gravar {0} via FTP; salvo em /Hdd1/launch.ini. No ABadAvatar, salve launch.ini em Usb0: no DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANTE para ABadAvatar + XeUnshackle:\n\nAnyLink360.xex e o Manager foram instalados no HD interno (Hdd1:), o que esta correto.\n\nPorem, o ABadAvatar le launch.ini do seu PEN DRIVE USB DO EXPLOIT (Usb0:), NAO do Hdd1:.\n\nCertifique-se de que launch.ini (com plugin1 = Hdd:\\AnyLink360.xex) esteja salvo em Usb0:\\launch.ini (no DashLaunch: pressione RB, selecione Usb0: e pressione X para salvar) antes de reiniciar.",
                "Enviar apenas firmware (NAO alterar launch.ini nem configuracoes)",
                "Modo apenas firmware: mantendo launch.ini, plugin e ajustes intactos.",
                "Firmware enviado! launch.ini e Aurora NAO foram modificados.",
                "AVISO: nao foi possivel baixar launch.ini via FTP; a gravacao foi ignorada para proteger o boot no Aurora.",
                "Nenhum launch.ini encontrado; Aurora detetado em {0} e mantido em Default = {0}.",
                "Origem dos arquivos (online / local):",
                "Ultima versao do GitHub (recomendado)",
                "Arquivos locais incluidos no instalador (sem conexao)",
                "GitHub baixa o plugin e o Manager mais recentes e verifica o SHA256. Sem conexao, sao usados os arquivos locais. Local usa os arquivos incluidos neste instalador sem internet." },
            // FR
            new[] { "AnyLink 360 v4.1 - Installateur", "Retour", "Suivant >", "Installer", "Quitter",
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
                "Erreur SHA256 : recu {0}",
                "Firmware dongle Bluetooth (Extraire du PC / Telecharger)...",
                "Optionnel : utilisez uniquement si votre dongle Bluetooth ne fonctionne pas par defaut.",
                "Firmware BT personnalise pret : {0} ({1} fichier(s))",
                "Installation du firmware Bluetooth personnalise ({0})...",
                "launch.ini enregistre dans {0}.",
                "AVERTISSEMENT : impossible d'ecrire {0} par FTP ; enregistre dans /Hdd1/launch.ini. Sur ABadAvatar, enregistrez launch.ini sur Usb0: dans DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANT pour ABadAvatar + XeUnshackle :\n\nAnyLink360.xex et le Manager ont ete installes sur le disque dur interne (Hdd1:), ce qui est correct.\n\nCependant, ABadAvatar lit launch.ini depuis votre CLE USB DE L'EXPLOIT (Usb0:), PAS depuis Hdd1:.\n\nAssurez-vous que launch.ini (avec plugin1 = Hdd:\\AnyLink360.xex) soit enregistre sur Usb0:\\launch.ini (dans DashLaunch : appuyez sur RB, selectionnez Usb0: et appuyez sur X pour enregistrer) avant de redemarrer.",
                "Envoyer uniquement le firmware (NE PAS modifier launch.ini ni les reglages)",
                "Mode firmware seul : launch.ini, plugin et reglages conserves intactes.",
                "Firmware envoye ! launch.ini et Aurora n'ont PAS ete modifies.",
                "AVERTISSEMENT : impossible de lire launch.ini via FTP ; ecriture annulee pour preserver votre demarrage Aurora.",
                "Aucun launch.ini trouve ; Aurora detecte sur {0} et configure dans Default = {0}.",
                "Source des fichiers (en ligne / locale) :",
                "Derniere version de GitHub (recommandee)",
                "Fichiers locaux inclus dans l'installateur (hors ligne)",
                "GitHub telecharge le plugin et le Manager les plus recents et verifie le SHA256. Sans connexion, les fichiers locaux sont utilises. Local utilise les fichiers inclus dans cet installateur sans internet." },
            // RU
            new[] { "AnyLink 360 v4.1 - Ustanovshchik", "Nazad", "Daleye >", "Ustanovit", "Vykhod",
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
                "Oshibka SHA256: polucheno {0}",
                "Proshivka Bluetooth-dongla (Izvlech s PK / Skachat iz interneta)...",
                "Optsionalno: tolko esli vash Bluetooth-dongl ne rabotayet so vstroennoy proshivkoy.",
                "Proshivka BT gotova: {0} ({1} fayl(ov))",
                "Ustanovka polzovatelskoy proshivki Bluetooth ({0})...",
                "launch.ini sokhranen v {0}.",
                "PREDUZPREZHDENIE: ne udalos zapisat {0} po FTP; sokhraneno v /Hdd1/launch.ini. Na ABadAvatar sokhranite launch.ini na Usb0: v DashLaunch (RB -> Usb0 -> X).",
                "VAZHNO dlya ABadAvatar + XeUnshackle:\n\nAnyLink360.xex i Manager ustanovleny na vnutrenniy HDD (Hdd1:) — eto pravilno.\n\nOdnako ABadAvatar chitayet launch.ini s USB-fleshki eksployta (Usb0:), a NE s Hdd1:.\n\nUbedites, chto launch.ini (s plugin1 = Hdd:\\AnyLink360.xex) sokhranen na Usb0:\\launch.ini (v DashLaunch: nazhmite RB, vyberite Usb0: i nazhmite X) pered perezagruzkoy.",
                "Tolko zagruzit proshivku (NE menyat launch.ini i nastroyki)",
                "Rezhim tolko proshivki: launch.ini, plagin i nastroyki ne izmenyayutsya.",
                "Proshivka zagruzhena! launch.ini i nastroyki Aurora NE izmeneny.",
                "VNIMANIE: ne udalos skachat launch.ini po FTP; perezapis otmenena dlya sokhraneniya zapuska Aurora.",
                "launch.ini otsutstvoval; nayden Aurora ({0}) i dobavlen v Default = {0}.",
                "Istochnik faylov (online / lokalno):",
                "Poslednyaya versiya s GitHub (rekomenduetsya)",
                "Lokalnye fayly vnutri ustanovshchika (bez seti)",
                "GitHub skachivayet noveyshiy plagin i Manager i proveryayet SHA256. Bez soedineniya ispolzuyutsya lokalnye fayly. Local ustanavlivayet fayly iz etogo ustanovshchika bez interneta." },
            // PL
            new[] { "AnyLink 360 v4.1 - Instalator", "Wstecz", "Dalej >", "Zainstaluj", "Wyjdź",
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
                "Niezgodnosc SHA256: otrzymano {0}",
                "Firmware dongla Bluetooth (Wyodrebnij z PC / Pobierz)...",
                "Opcjonalnie: uzyj tylko jesli adapter Bluetooth nie dziala domyslnie.",
                "Wlasny firmware BT gotowy: {0} ({1} plik(ow))",
                "Instalowanie wlasnego firmware Bluetooth ({0})...",
                "launch.ini zapisany w {0}.",
                "OSTRZEZENIE: nie udalo sie zapisac {0} przez FTP; zapisano w /Hdd1/launch.ini. Na ABadAvatar zapisz launch.ini na Usb0: w DashLaunch (RB -> Usb0 -> X).",
                "WAZNE dla ABadAvatar + XeUnshackle:\n\nAnyLink360.xex oraz Manager zostaly zainstalowane na wewnetrznym HDD (Hdd1:), co jest poprawne.\n\nJednak ABadAvatar wczytuje launch.ini z PENDRIVE'A EXPLOITU (Usb0:), a NIE z Hdd1:.\n\nUpewnij sie, ze launch.ini (z plugin1 = Hdd:\\AnyLink360.xex) jest zapisany w Usb0:\\launch.ini (w DashLaunch: nacisnij RB, wybierz Usb0: i nacisnij X) przed ponownym uruchomieniem.",
                "Wyslij tylko firmware (NIE zmieniaj launch.ini ani ustawien)",
                "Tryb samego firmware: zachowanie launch.ini, pluginu i ustawien bez zmian.",
                "Firmware wyslany! Plik launch.ini i Aurora NIE zostaly zmienione.",
                "OSTRZEZENIE: nie udalo sie pobrac launch.ini przez FTP; pominieto nadpisanie aby chronic start Aurora.",
                "Brak launch.ini na dysku; wykryto Aurora ({0}) i ustawiono Default = {0}.",
                "Zrodlo plikow (online / lokalne):",
                "Najnowsza wersja z GitHub (zalecane)",
                "Pliki lokalne dolaczone do instalatora (offline)",
                "GitHub pobiera najnowszy plugin i Manager oraz sprawdza SHA256. Bez polaczenia uzywane sa pliki lokalne. Local uzywa plikow dolaczonych do tego instalatora bez internetu." },
            // DE
            new[] { "AnyLink 360 v4.1 - Installationsprogramm", "Zurück", "Weiter >", "Installieren", "Beenden",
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
                "SHA256-Pruefsummenfehler: erhalten {0}",
                "Bluetooth-Dongle-Firmware (Vom PC extrahieren / Herunterladen)...",
                "Optional: nur verwenden, wenn Ihr Bluetooth-Dongle nicht standardmaessig funktioniert.",
                "Benutzerdefinierte BT-Firmware bereit: {0} ({1} Datei(en))",
                "Installiere benutzerdefinierte Bluetooth-Firmware ({0})...",
                "launch.ini gespeichert in {0}.",
                "WARNUNG: {0} konnte nicht per FTP geschrieben werden; stattdessen in /Hdd1/launch.ini gespeichert. Speichern Sie launch.ini bei ABadAvatar in DashLaunch auf Usb0: (RB -> Usb0 -> X).",
                "WICHTIG fuer ABadAvatar + XeUnshackle:\n\nAnyLink360.xex und der Manager wurden auf der internen Festplatte (Hdd1:) installiert — das ist richtig.\n\nABadAvatar liest launch.ini jedoch von Ihrem EXPLOIT-USB-STICK (Usb0:), NICHT von Hdd1:.\n\nBitte stellen Sie vor dem Neustart sicher, dass launch.ini (mit plugin1 = Hdd:\\AnyLink360.xex) auf Usb0:\\launch.ini gespeichert ist (in DashLaunch: RB druecken, Usb0: waehlen und X zum Speichern druecken).",
                "Nur Firmware hochladen (launch.ini und Einstellungen NICHT aendern)",
                "Nur-Firmware-Modus: launch.ini, Plugin und Einstellungen bleiben unveraendert.",
                "Firmware-Upload abgeschlossen! launch.ini und Aurora blieben unveraendert.",
                "WARNUNG: vorhandene launch.ini konnte per FTP nicht gelesen werden; Ueberschreiben zum Schutz von Aurora uebersprungen.",
                "Keine launch.ini gefunden; Aurora unter {0} erkannt und als Default = {0} eingetragen.",
                "Dateiquelle (Online / Lokal):",
                "Neueste Version von GitHub (empfohlen)",
                "Lokale Dateien im Installer enthalten (offline)",
                "GitHub laedt das neueste Plugin und den Manager herunter und prueft SHA256. Ohne Verbindung werden die lokalen Dateien verwendet. Lokal verwendet die in diesem Installer enthaltenen Dateien ohne Internet." }
        };

        // Textos nuevos de la variante Peer Pressure + pploader. Se mantienen
        // separados de kTr para no alterar los indices existentes.
        private static readonly string[][] kPpTr = new string[7][] {
            // EN
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "WARNING: the Peer Pressure / pploader variant is experimental and is not an official Peer Pressure feature.\n\nLoading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting. Keep a USB stick with a clean pploader.ini ready for recovery.\n\nUse at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.",
                "Peer Pressure / pploader was not found at Hdd:\\PeerPressure. Install Peer Pressure and run the PPLoader Installer on the console first.",
                "pploader.ini already has all five plugin slots in use. Free a slot or add AnyLink manually; the installer will not overwrite another plugin.",
                "AnyLink registered in pploader.ini as Plugin{0}.",
                "Installing plugin in Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink installed for Peer Pressure. Reboot the console; pploader will load AnyLink360.xex.",
                "Experimental. Needs Peer Pressure + PPLoader. Installs to Hdd:\\PeerPressure and edits pploader.ini.",
                "Peer Pressure requires the Xbox mechanical HDD. Connect the HDD to the PC or use FTP mode. A USB drive can hold pploader.ini, but the HDD must be present."
            },
            // ES
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "ADVERTENCIA: la variante Peer Pressure / pploader es experimental y no es una funcion oficial de Peer Pressure.\n\nCargar hooks de kernel/XAM mediante pploader puede causar inestabilidad, cuelgues, perdida de entrada o impedir que la consola arranque. Ten un USB con un pploader.ini limpio para recuperacion.\n\nUsalo bajo tu propio riesgo. No me hago responsable de consolas brickeadas, danos a la NAND o perdida de datos.",
                "No se encontro Peer Pressure / pploader en Hdd:\\PeerPressure. Instala Peer Pressure y ejecuta PPLoader Installer en la consola primero.",
                "pploader.ini ya tiene los cinco slots de plugins ocupados. Libera un slot o agrega AnyLink manualmente; el instalador no sobrescribira otro plugin.",
                "AnyLink registrado en pploader.ini como Plugin{0}.",
                "Instalando plugin en Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink instalado para Peer Pressure. Reinicia la consola; pploader cargara AnyLink360.xex.",
                "Experimental. Requiere Peer Pressure + PPLoader. Se instala en Hdd:\\PeerPressure y edita pploader.ini.",
                "Peer Pressure requiere el disco duro mecanico de la Xbox. Conecta el HDD al PC o usa el modo FTP. Un USB puede contener pploader.ini, pero el HDD debe estar presente."
            },
            // PT (English fallback)
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "WARNING: the Peer Pressure / pploader variant is experimental and is not an official Peer Pressure feature.\n\nLoading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting. Keep a USB stick with a clean pploader.ini ready for recovery.\n\nUse at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.",
                "Peer Pressure / pploader was not found at Hdd:\\PeerPressure. Install Peer Pressure and run the PPLoader Installer on the console first.",
                "pploader.ini already has all five plugin slots in use. Free a slot or add AnyLink manually; the installer will not overwrite another plugin.",
                "AnyLink registered in pploader.ini as Plugin{0}.",
                "Installing plugin in Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink installed for Peer Pressure. Reboot the console; pploader will load AnyLink360.xex.",
                "Experimental. Needs Peer Pressure + PPLoader. Installs to Hdd:\\PeerPressure and edits pploader.ini.",
                "Peer Pressure requires the Xbox mechanical HDD. Connect the HDD to the PC or use FTP mode. A USB drive can hold pploader.ini, but the HDD must be present."
            },
            // FR (English fallback)
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "WARNING: the Peer Pressure / pploader variant is experimental and is not an official Peer Pressure feature.\n\nLoading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting. Keep a USB stick with a clean pploader.ini ready for recovery.\n\nUse at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.",
                "Peer Pressure / pploader was not found at Hdd:\\PeerPressure. Install Peer Pressure and run the PPLoader Installer on the console first.",
                "pploader.ini already has all five plugin slots in use. Free a slot or add AnyLink manually; the installer will not overwrite another plugin.",
                "AnyLink registered in pploader.ini as Plugin{0}.",
                "Installing plugin in Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink installed for Peer Pressure. Reboot the console; pploader will load AnyLink360.xex.",
                "Experimental. Needs Peer Pressure + PPLoader. Installs to Hdd:\\PeerPressure and edits pploader.ini.",
                "Peer Pressure requires the Xbox mechanical HDD. Connect the HDD to the PC or use FTP mode. A USB drive can hold pploader.ini, but the HDD must be present."
            },
            // RU (English fallback)
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "WARNING: the Peer Pressure / pploader variant is experimental and is not an official Peer Pressure feature.\n\nLoading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting. Keep a USB stick with a clean pploader.ini ready for recovery.\n\nUse at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.",
                "Peer Pressure / pploader was not found at Hdd:\\PeerPressure. Install Peer Pressure and run the PPLoader Installer on the console first.",
                "pploader.ini already has all five plugin slots in use. Free a slot or add AnyLink manually; the installer will not overwrite another plugin.",
                "AnyLink registered in pploader.ini as Plugin{0}.",
                "Installing plugin in Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink installed for Peer Pressure. Reboot the console; pploader will load AnyLink360.xex.",
                "Experimental. Needs Peer Pressure + PPLoader. Installs to Hdd:\\PeerPressure and edits pploader.ini.",
                "Peer Pressure requires the Xbox mechanical HDD. Connect the HDD to the PC or use FTP mode. A USB drive can hold pploader.ini, but the HDD must be present."
            },
            // PL (English fallback)
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "WARNING: the Peer Pressure / pploader variant is experimental and is not an official Peer Pressure feature.\n\nLoading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting. Keep a USB stick with a clean pploader.ini ready for recovery.\n\nUse at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.",
                "Peer Pressure / pploader was not found at Hdd:\\PeerPressure. Install Peer Pressure and run the PPLoader Installer on the console first.",
                "pploader.ini already has all five plugin slots in use. Free a slot or add AnyLink manually; the installer will not overwrite another plugin.",
                "AnyLink registered in pploader.ini as Plugin{0}.",
                "Installing plugin in Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink installed for Peer Pressure. Reboot the console; pploader will load AnyLink360.xex.",
                "Experimental. Needs Peer Pressure + PPLoader. Installs to Hdd:\\PeerPressure and edits pploader.ini.",
                "Peer Pressure requires the Xbox mechanical HDD. Connect the HDD to the PC or use FTP mode. A USB drive can hold pploader.ini, but the HDD must be present."
            },
            // DE (English fallback)
            new[] {
                "Peer Pressure + pploader (EXPERIMENTAL)  ->  AnyLink360_PeerPressure.xex",
                "WARNING: the Peer Pressure / pploader variant is experimental and is not an official Peer Pressure feature.\n\nLoading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting. Keep a USB stick with a clean pploader.ini ready for recovery.\n\nUse at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.",
                "Peer Pressure / pploader was not found at Hdd:\\PeerPressure. Install Peer Pressure and run the PPLoader Installer on the console first.",
                "pploader.ini already has all five plugin slots in use. Free a slot or add AnyLink manually; the installer will not overwrite another plugin.",
                "AnyLink registered in pploader.ini as Plugin{0}.",
                "Installing plugin in Hdd:\\PeerPressure\\AnyLink360.xex (pploader)...",
                "AnyLink installed for Peer Pressure. Reboot the console; pploader will load AnyLink360.xex.",
                "Experimental. Needs Peer Pressure + PPLoader. Installs to Hdd:\\PeerPressure and edits pploader.ini.",
                "Peer Pressure requires the Xbox mechanical HDD. Connect the HDD to the PC or use FTP mode. A USB drive can hold pploader.ini, but the HDD must be present."
            }
        };

        private string T(int key) { return kTr[currentLang][key]; }
        private string Tf(int key, params object[] args) { return string.Format(T(key), args); }
        private string P(int key) { return kPpTr[currentLang][key]; }
        private string Pf(int key, params object[] args) { return string.Format(P(key), args); }

        public InstallerForm()
        {
            Text = "AnyLink 360 v4.1 - Installer";
            Size = new Size(680, 670);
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
            bool hasPlugin = File.Exists(Path.Combine(exeDir, "AnyLink360_RGH.xex")) &&
                             File.Exists(Path.Combine(exeDir, "AnyLink360_XeUnshackle.xex")) &&
                             File.Exists(Path.Combine(exeDir, "AnyLink360_PeerPressure.xex"));
            bool hasManager = File.Exists(Path.Combine(exeDir, "Apps", "AnyLink 360 Manager", "default.xex"));
            bool hasFirmware = Directory.Exists(Path.Combine(exeDir, "firmware"));
            // El payload embebido es la fuente de verdad del instalador. Antes se
            // preferian los archivos que habia junto al .exe; si el usuario lo
            // ejecutaba desde una carpeta de proyecto con un Apps/ viejo, se
            // instalaba un Manager antiguo con el plugin nuevo y el Manager
            // mostraba "PLUGIN ON DISK - REBOOT CONSOLE". Solo se usa el modo
            // local si se pide expresamente para desarrollo.
            bool useLocalPayload = string.Equals(
                Environment.GetEnvironmentVariable("ANYLINK360_USE_LOCAL_PAYLOAD"),
                "1",
                StringComparison.Ordinal);
            if (useLocalPayload && hasPlugin && hasManager && hasFirmware)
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

        private string L(string en, string es)
        {
            return currentLang == 1 ? es : en;
        }

        private static bool IsSafeAssetName(string s)
        {
            if (string.IsNullOrEmpty(s) || s.Length >= 128) return false;
            if (s.Contains("..")) return false;
            foreach (char c in s)
            {
                if (c == '/' || c == '\\' || c == ':' || c == '?' || c == '*' ||
                    c == '"' || c == '<' || c == '>' || c == '|') return false;
            }
            return true;
        }

        private static bool IsHex64(string s)
        {
            if (string.IsNullOrEmpty(s) || s.Length != 64) return false;
            foreach (char c in s)
            {
                bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
                if (!ok) return false;
            }
            return true;
        }

        private static string Sha256Hex(byte[] data)
        {
            using (var sha = SHA256.Create())
            {
                byte[] h = sha.ComputeHash(data);
                var sb = new StringBuilder(h.Length * 2);
                foreach (byte b in h) sb.Append(b.ToString("x2"));
                return sb.ToString();
            }
        }

        private static string LatestReleaseBaseUrl()
        {
            string env = Environment.GetEnvironmentVariable("ANYLINK360_GITHUB_BASE");
            if (!string.IsNullOrWhiteSpace(env))
            {
                env = env.Trim();
                return env.TrimEnd('/') + "/";
            }
            return "https://github.com/Tupapa2712/AnyLink360/releases/latest/download/";
        }

        private static byte[] DownloadBytesLimited(HttpClient http, string url, long maxBytes)
        {
            using (var resp = http.GetAsync(url, HttpCompletionOption.ResponseHeadersRead).GetAwaiter().GetResult())
            {
                if (!resp.IsSuccessStatusCode)
                    throw new Exception("HTTP " + (int)resp.StatusCode + " en " + url);
                var len = resp.Content.Headers.ContentLength;
                if (len.HasValue && len.Value > maxBytes)
                    throw new Exception("Respuesta demasiado grande");
                using (var stream = resp.Content.ReadAsStreamAsync().GetAwaiter().GetResult())
                using (var ms = new MemoryStream())
                {
                    byte[] buf = new byte[65536];
                    long total = 0;
                    int n;
                    while ((n = stream.Read(buf, 0, buf.Length)) > 0)
                    {
                        total += n;
                        if (total > maxBytes) throw new Exception("Respuesta demasiado grande");
                        ms.Write(buf, 0, n);
                    }
                    return ms.ToArray();
                }
            }
        }

        private static string DownloadTextLimited(HttpClient http, string url, long maxBytes)
        {
            return DecodeTextSmart(DownloadBytesLimited(http, url, maxBytes));
        }

        private sealed class LatestReleaseManifest
        {
            public string Version = "";
            public readonly Dictionary<string, string> Values =
                new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        }

        private static LatestReleaseManifest ParseLatestReleaseManifest(string text)
        {
            var m = new LatestReleaseManifest();
            foreach (var rawLine in text.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries))
            {
                string line = rawLine.Trim();
                if (line.Length == 0 || line.StartsWith("#") || line.StartsWith(";")) continue;
                int eq = line.IndexOf('=');
                if (eq < 1) continue;
                string key = line.Substring(0, eq).Trim();
                string val = line.Substring(eq + 1).Trim();
                if (key.Length == 0) continue;
                m.Values[key] = val;
            }
            string manifestValue;
            if (!m.Values.TryGetValue("manifest", out manifestValue) || manifestValue != "1")
                throw new Exception("update.txt sin manifest=1");
            if (!m.Values.TryGetValue("version", out m.Version) || string.IsNullOrWhiteSpace(m.Version))
                throw new Exception("update.txt sin version");
            return m;
        }

        private bool TryDownloadLatestFromGitHub(out string pluginPath, out string managerPath, out string versionText)
        {
            pluginPath = null;
            managerPath = null;
            versionText = null;

            string assetKey, shaKey;
            if (rbPP != null && rbPP.Checked)
            {
                assetKey = "pp";
                shaKey = "sha256_pp";
            }
            else if (rbRgh != null && rbRgh.Checked)
            {
                assetKey = "rgh";
                shaKey = "sha256_rgh";
            }
            else
            {
                assetKey = "xe";
                shaKey = "sha256_xe";
            }

            string baseUrl = LatestReleaseBaseUrl();
            Log(L("Checking the latest release on GitHub...", "Buscando la última versión de GitHub..."));
            string tempDir = null;
            try
            {
                using (var http = new HttpClient { Timeout = TimeSpan.FromSeconds(15) })
                {
                    http.DefaultRequestHeaders.UserAgent.ParseAdd("AnyLink360-Installer");
                    string manifestText = DownloadTextLimited(http, baseUrl + "update.txt", 16384);
                    LatestReleaseManifest manifest = ParseLatestReleaseManifest(manifestText);

                    string assetName, assetSha, managerName, managerSha;
                    if (!manifest.Values.TryGetValue(assetKey, out assetName) ||
                        !manifest.Values.TryGetValue(shaKey, out assetSha) ||
                        !manifest.Values.TryGetValue("manager", out managerName) ||
                        !manifest.Values.TryGetValue("sha256_manager", out managerSha))
                    {
                        throw new Exception("update.txt no incluye los assets necesarios");
                    }
                    if (!IsSafeAssetName(assetName) || !IsSafeAssetName(managerName))
                        throw new Exception("Nombre de asset inválido");
                    if (!IsHex64(assetSha) || !IsHex64(managerSha))
                        throw new Exception("SHA256 inválido");

                    byte[] pluginBytes = DownloadBytesLimited(http, baseUrl + assetName, 32L * 1024L * 1024L);
                    byte[] managerBytes = DownloadBytesLimited(http, baseUrl + managerName, 32L * 1024L * 1024L);
                    if (!string.Equals(Sha256Hex(pluginBytes), assetSha, StringComparison.OrdinalIgnoreCase))
                        throw new Exception("SHA256 incorrecto para " + assetName);
                    if (!string.Equals(Sha256Hex(managerBytes), managerSha, StringComparison.OrdinalIgnoreCase))
                        throw new Exception("SHA256 incorrecto para " + managerName);

                    tempDir = Path.Combine(Path.GetTempPath(), "AnyLink360_GitHub_" + Guid.NewGuid().ToString("N"));
                    Directory.CreateDirectory(tempDir);
                    string pluginFile = Path.Combine(tempDir, assetName);
                    string managerFile = Path.Combine(tempDir, managerName);
                    File.WriteAllBytes(pluginFile, pluginBytes);
                    File.WriteAllBytes(managerFile, managerBytes);

                    if (!string.IsNullOrEmpty(githubTempDir))
                    {
                        try { if (Directory.Exists(githubTempDir)) Directory.Delete(githubTempDir, true); } catch { }
                    }
                    githubTempDir = tempDir;
                    pluginPath = pluginFile;
                    managerPath = managerFile;
                    versionText = manifest.Version;
                    Log(L("Using latest GitHub release v" + versionText +
                          " (plugin + Manager, SHA256 verified).",
                          "Usando la última versión de GitHub v" + versionText +
                          " (plugin + Manager, SHA256 verificado)."));
                    return true;
                }
            }
            catch (Exception ex)
            {
                if (!string.IsNullOrEmpty(tempDir))
                {
                    try { if (Directory.Exists(tempDir)) Directory.Delete(tempDir, true); } catch { }
                }
                Log(L("Could not use the GitHub latest release; using the embedded payload. (" + ex.Message + ")",
                      "No se pudo usar la última versión de GitHub; se usará el payload integrado. (" + ex.Message + ")"));
                return false;
            }
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (isInstalling)
            {
                e.Cancel = true;
                return;
            }
            base.OnFormClosing(e);
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            base.OnFormClosed(e);
            if (!string.IsNullOrEmpty(tempPayloadDir))
            {
                try { if (Directory.Exists(tempPayloadDir)) Directory.Delete(tempPayloadDir, true); } catch { }
            }
            if (!string.IsNullOrEmpty(githubTempDir))
            {
                try { if (Directory.Exists(githubTempDir)) Directory.Delete(githubTempDir, true); } catch { }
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

            pnlContent = new Panel { Location = new Point(24, 92), Size = new Size(620, 465) };

            btnBack = MakeButton(T(1), new Point(24, 572), 110, Color.FromArgb(45, 52, 66), Color.White);
            btnBack.Click += (s, e) => ShowPage((currentPage == 3 && chkBtFwOnly != null && chkBtFwOnly.Checked) ? 1 : currentPage - 1);
            btnNext = MakeButton(T(2), new Point(534, 572), 110, Green, Color.Black);
            btnNext.Click += (s, e) => OnNext();
            btnCancel = MakeButton(T(4), new Point(144, 572), 110, Color.FromArgb(60, 26, 26), Color.White);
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
            if (chkXboxWirelessFw != null) chkXboxWirelessFw.Text = T(46);
            if (lblP1FwHint != null) lblP1FwHint.Text = T(47);
            if (btnBtFwTool != null) btnBtFwTool.Text = T(52);
            if (chkBtFwOnly != null) chkBtFwOnly.Text = T(59);
            UpdateBtFwStatusLabel();
            if (rbRgh != null) rbRgh.Text = T(6);
            if (rbXeu != null) rbXeu.Text = T(7);
            if (rbPP != null) rbPP.Text = P(0);
            RefreshVariantHint();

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
            if (lblSource != null) lblSource.Text = T(64);
            if (rbSrcGitHub != null) rbSrcGitHub.Text = T(65);
            if (rbSrcLocal != null) rbSrcLocal.Text = T(66);
            if (lblSourceHint != null) lblSourceHint.Text = T(67);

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
            // Cada grupo de radios va en su propio Panel: en WinForms los
            // RadioButton del mismo contenedor son mutuamente excluyentes.
            var pnlVariants = new Panel { Location = new Point(0, 36), Size = new Size(610, 104) };
            rbRgh = MakeRadio(T(6), new Point(16, 8));
            rbXeu = MakeRadio(T(7), new Point(16, 40));
            rbPP = MakeRadio(P(0), new Point(16, 72));
            rbRgh.Checked = true;
            pnlVariants.Controls.AddRange(new Control[] { rbRgh, rbXeu, rbPP });
            lblP1Hint = new Label
            {
                Text = T(8),
                Location = new Point(16, 140), Size = new Size(590, 30), AutoSize = false, ForeColor = Color.LightGray
            };
            chkXboxWirelessFw = new CheckBox
            {
                Text = T(46),
                Location = new Point(16, 176),
                Size = new Size(590, 36),
                AutoSize = false,
                Checked = false,
                ForeColor = Color.White
            };
            lblP1FwHint = new Label
            {
                Text = T(47),
                Location = new Point(36, 214),
                Size = new Size(570, 26),
                ForeColor = Color.LightGray
            };
            btnBtFwTool = MakeButton(T(52), new Point(16, 244), 480, Color.FromArgb(48, 56, 74), Amber);
            btnBtFwTool.Font = new Font("Segoe UI", 9f, FontStyle.Bold);
            btnBtFwTool.Click += (s, e) => OpenBtFirmwareTool();
            lblP1BtFwStatus = new Label
            {
                Text = T(53),
                Location = new Point(16, 280),
                Size = new Size(590, 22),
                ForeColor = Color.LightGray
            };
            chkBtFwOnly = new CheckBox
            {
                Text = T(59),
                Location = new Point(16, 304),
                Size = new Size(590, 36),
                AutoSize = false,
                Checked = false,
                ForeColor = Amber
            };
            var pnlSourceGroup = new Panel { Location = new Point(0, 344), Size = new Size(610, 121) };
            lblSource = new Label
            {
                Text = T(64),
                Location = new Point(16, 6),
                AutoSize = true,
                Font = new Font("Segoe UI", 10f, FontStyle.Bold),
                ForeColor = Color.White
            };
            rbSrcGitHub = MakeRadio(T(65), new Point(24, 34));
            rbSrcLocal = MakeRadio(T(66), new Point(24, 60));
            rbSrcGitHub.Checked = true;
            lblSourceHint = new Label
            {
                Text = T(67),
                Location = new Point(40, 90),
                Size = new Size(570, 30),
                AutoSize = false,
                ForeColor = Color.LightGray,
                Font = new Font("Segoe UI", 8.5f)
            };
            pnlSourceGroup.Controls.AddRange(new Control[] { lblSource, rbSrcGitHub, rbSrcLocal, lblSourceHint });
            EventHandler refreshVariantHint = (s, e) => RefreshVariantHint();
            rbRgh.CheckedChanged += refreshVariantHint;
            rbXeu.CheckedChanged += refreshVariantHint;
            rbPP.CheckedChanged += refreshVariantHint;
            pages = new Panel[4];
            pages[0] = WrapPage(new Control[] { lblP1Title, pnlVariants, lblP1Hint, chkXboxWirelessFw, lblP1FwHint, btnBtFwTool, lblP1BtFwStatus, chkBtFwOnly, pnlSourceGroup });
        }

        private void RefreshVariantHint()
        {
            if (lblP1Hint == null) return;
            if (rbPP != null && rbPP.Checked)
            {
                lblP1Hint.Text = P(7);
                lblP1Hint.ForeColor = Amber;
            }
            else
            {
                lblP1Hint.Text = T(8);
                lblP1Hint.ForeColor = Color.LightGray;
            }
        }

        private void UpdateBtFwStatusLabel()
        {
            if (lblP1BtFwStatus == null) return;
            if (customBtFirmwares.Count == 0)
            {
                lblP1BtFwStatus.ForeColor = Color.LightGray;
                lblP1BtFwStatus.Text = T(53);
            }
            else
            {
                lblP1BtFwStatus.ForeColor = Green;
                lblP1BtFwStatus.Text = Tf(54, string.Join(", ", customBtFirmwares.Keys), customBtFirmwares.Count);
            }
        }

        private void OpenBtFirmwareTool()
        {
            using (var dlg = new BtFirmwareDialog(customBtFirmwares, currentLang == 1))
            {
                dlg.ShowDialog(this);
                UpdateBtFwStatusLabel();
            }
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
            rbFtp.Checked = true;

            cmbDrive = new ComboBox
            {
                Location = new Point(40, 130), Width = 180, DropDownStyle = ComboBoxStyle.DropDownList,
                BackColor = Card, ForeColor = Color.White, FlatStyle = FlatStyle.Flat
            };
            string sysRoot = Path.GetPathRoot(Environment.SystemDirectory) ?? "C:\\";
            foreach (var d in DriveInfo.GetDrives())
            {
                if (!d.IsReady) continue;
                if (string.Equals(d.Name, sysRoot, StringComparison.OrdinalIgnoreCase)) continue;
                try { if (Directory.Exists(Path.Combine(d.Name, "Windows", "System32"))) continue; } catch { }
                cmbDrive.Items.Add(d.Name + "  (" + d.DriveType + ")");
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
            ToggleDest();

            pages[1] = WrapPage(new Control[] { lblP2Title, rbDrive, rbFtp, cmbDrive, lblDriveInfo, lblP2FtpData, lblP2Ip, txtIp, lblP2User, txtUser, lblP2Pass, txtPass });
        }

        private void ToggleDest()
        {
            bool ftp = rbFtp.Checked;
            cmbDrive.Enabled = !ftp;
            lblDriveInfo.Enabled = !ftp;
            txtIp.Enabled = txtUser.Enabled = txtPass.Enabled = ftp;
            if (!ftp)
            {
                if (cmbDrive.Items.Count == 0)
                {
                    lblDriveInfo.ForeColor = Amber;
                    lblDriveInfo.Text = "No external / Xbox drive detected (C:\\ Windows drive hidden for safety).";
                }
                else
                {
                    UpdateDriveInfo();
                }
            }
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
                // Nota: los discos externos USB/SATA que Windows reporta como "Fixed"
                // no se distinguen de un HDD interno sin WMI (System.Management).
                // El script PowerShell (AnyLink360_Installer.ps1) si lo hace via CIM.
                switch (di.DriveType)
                {
                    case DriveType.Removable: return "usb";
                    case DriveType.Fixed:     return "hdd";
                    case DriveType.CDRom:     return "cd";
                    case DriveType.Network:   return "network";
                    default:                  return "unknown";
                }
            }
            catch { return "unknown"; }
        }

        // ----------------------------------------------------------------
        // Paso 3: conflictos (se detectan al pulsar Siguiente)
        // ----------------------------------------------------------------
        private void BuildConflictPage()
        {
            lblP3Title = new Label { Text = T(16), Location = new Point(8, 10), AutoSize = true, Font = new Font("Segoe UI", 10.5f, FontStyle.Bold) };
            lblLaunchSource = new Label
            {
                Text = "",
                Location = new Point(8, 36),
                Size = new Size(600, 20),
                ForeColor = Color.LightGray
            };
            lvConflicts = new ListView
            {
                Location = new Point(8, 60), Size = new Size(600, 185), View = View.Details,
                FullRowSelect = true, GridLines = true, BackColor = Card, ForeColor = Color.White,
                HideSelection = false, MultiSelect = false
            };
            lvConflicts.Columns.Add("Slot", 90);
            lvConflicts.Columns.Add("Plugin", 500);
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
            pages[2] = WrapPage(new Control[] { lblP3Title, lblLaunchSource, lvConflicts, chkRemove, lblConflictInfo });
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
            int occupiedCount = 0;
            if (!string.IsNullOrEmpty(launchRaw))
            {
                foreach (var line in launchRaw.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries))
                {
                    string trimmed = line.Trim();
                    if (trimmed.Length == 0 || trimmed[0] == ';' || trimmed[0] == '#') continue;
                    var m = Regex.Match(trimmed, @"^\s*plugin\s*([1-5])\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                    if (!m.Success) continue;
                    int slotNum = int.Parse(m.Groups[1].Value);
                    string slotName = "plugin" + slotNum;
                    string path = m.Groups[2].Value;
                    int semi = path.IndexOf(';');
                    if (semi >= 0) path = path.Substring(0, semi);
                    path = path.Trim().Trim('"');
                    if (string.IsNullOrEmpty(path)) continue;
                    if (string.IsNullOrEmpty(slotContent[slotNum])) occupiedCount++;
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

            if (lblLaunchSource != null)
            {
                lblLaunchSource.Text = string.IsNullOrEmpty(lastLaunchStatus)
                    ? ""
                    : (lastLaunchStatus + "  (" + occupiedCount + "/5)");
                lblLaunchSource.ForeColor = launchIniDownloadError ? Red : (launchIniFound ? Green : Amber);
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
            if (currentPage == 0)
            {
                if (rbPP != null && rbPP.Checked)
                {
                    var risk = MessageBox.Show(P(1), T(44), MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                    if (risk != DialogResult.Yes) return;
                }
                ShowPage(1);
                return;
            }
            if (currentPage == 1)
            {
                useFtp = rbFtp.Checked;
                ftpDiscoveredRoots.Clear();
                if (useFtp)
                {
                    ftpHost = txtIp.Text.Trim();
                    ftpUser = txtUser.Text.Trim();
                    ftpPass = txtPass.Text;
                    if (string.IsNullOrEmpty(ftpHost)) { MessageBox.Show(T(41)); return; }
                    try
                    {
                        FtpTestConnection(6000);
                        ftpDiscoveredRoots = FtpListNames("/", 4000);
                    }
                    catch (Exception ex)
                    {
                        MessageBox.Show("FTP connection failed (" + ftpHost + "): " + ex.Message,
                            T(44), MessageBoxButtons.OK, MessageBoxIcon.Error);
                        return;
                    }
                }
                else
                {
                    if (cmbDrive.SelectedIndex < 0)
                    {
                        MessageBox.Show("No external / Xbox drive selected. Connect an Xbox drive or select FTP.",
                            T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return;
                    }
                    string driveName = cmbDrive.SelectedItem.ToString().Substring(0, 2);
                    string candidateRoot = driveName + "\\";
                    string sysRoot = Path.GetPathRoot(Environment.SystemDirectory) ?? "C:\\";
                    bool isOsDrive = string.Equals(candidateRoot, sysRoot, StringComparison.OrdinalIgnoreCase);
                    try { if (Directory.Exists(Path.Combine(candidateRoot, "Windows", "System32"))) isOsDrive = true; } catch { }
                    if (isOsDrive)
                    {
                        MessageBox.Show("Cannot install to your Windows system drive (" + candidateRoot + "). Connect an Xbox drive or select FTP.",
                            T(44), MessageBoxButtons.OK, MessageBoxIcon.Error);
                        return;
                    }
                    var di = new DriveInfo(driveName);
                    string cls = ClassifyDrive(di);
                    if (rbPP != null && rbPP.Checked && (cls == "usb" || cls == "external"))
                    {
                        MessageBox.Show(P(8), T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return;
                    }
                    if (cls == "usb" || cls == "external")
                    {
                        var r = MessageBox.Show(
                            Tf(43, driveName),
                            T(44), MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                        if (r != DialogResult.Yes) return;
                    }
                    driveRoot = candidateRoot;
                }
                if (chkBtFwOnly != null && chkBtFwOnly.Checked)
                {
                    ShowPage(3);
                    RunInstall();
                    return;
                }
                if (rbPP != null && rbPP.Checked)
                {
                    if (!PreparePeerPressureInstall()) return;
                    ShowPage(3);
                    RunInstall();
                    return;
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

        private static string DecodeTextSmart(byte[] data)
        {
            if (data == null || data.Length == 0) return "";
            string s;
            if (data.Length >= 2 && data[0] == 0xFF && data[1] == 0xFE)
            {
                s = Encoding.Unicode.GetString(data, 2, data.Length - 2);
            }
            else if (data.Length >= 2 && data[0] == 0xFE && data[1] == 0xFF)
            {
                s = Encoding.BigEndianUnicode.GetString(data, 2, data.Length - 2);
            }
            else if (data.Length >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
            {
                s = new UTF8Encoding(false).GetString(data, 3, data.Length - 3);
            }
            else
            {
                int sample = Math.Min(data.Length - (data.Length % 2), 128);
                int evenNulls = 0, oddNulls = 0, pairs = sample / 2;
                for (int i = 0; i < sample; i += 2)
                {
                    if (data[i] == 0) evenNulls++;
                    if (data[i + 1] == 0) oddNulls++;
                }
                if (pairs >= 2 && oddNulls > pairs / 3 && evenNulls == 0)
                    s = Encoding.Unicode.GetString(data);
                else if (pairs >= 2 && evenNulls > pairs / 3 && oddNulls == 0)
                    s = Encoding.BigEndianUnicode.GetString(data);
                else
                    s = new UTF8Encoding(false).GetString(data);
            }
            if (s.Length > 0 && s[0] == '\uFEFF') s = s.Substring(1);
            return s.Replace("\0", "");
        }

        private void ReadLaunchIni()
        {
            launchRaw = "";
            launchBackupRaw = "";
            lastLaunchStatus = "";
            launchIniFound = false;
            launchIniDownloadError = false;
            bool isBadAvatar = (rbXeu != null && rbXeu.Checked);
            launchFtpPath = isBadAvatar ? "/Usb0/launch.ini" : "/Hdd1/launch.ini";
            if (useFtp)
            {
                var probeRoots = new List<string>();
                Action<string> addProbe = (r) =>
                {
                    if (string.IsNullOrWhiteSpace(r)) return;
                    string norm = "/" + r.Trim().Trim('/', '\\');
                    if (norm == "/" ||
                        norm.Equals("/Flash", StringComparison.OrdinalIgnoreCase) ||
                        norm.Equals("/Game", StringComparison.OrdinalIgnoreCase) ||
                        norm.Equals("/DVD", StringComparison.OrdinalIgnoreCase) ||
                        norm.Equals("/System", StringComparison.OrdinalIgnoreCase) ||
                        norm.Equals("/SysExt", StringComparison.OrdinalIgnoreCase) ||
                        norm.Equals("/HddX", StringComparison.OrdinalIgnoreCase)) return;
                    if (!probeRoots.Any(x => string.Equals(x, norm, StringComparison.OrdinalIgnoreCase)))
                        probeRoots.Add(norm);
                };

                string[] preferred = isBadAvatar
                    ? new[] { "/Usb0", "/Usb1", "/Hdd1", "/OnBoardMU", "/IntMu", "/IntMU", "/Hdd" }
                    : new[] { "/Hdd1", "/OnBoardMU", "/IntMu", "/IntMU", "/Usb0", "/Usb1", "/Hdd" };

                if (ftpDiscoveredRoots.Count > 0)
                {
                    foreach (var p in preferred)
                    {
                        var hit = ftpDiscoveredRoots.FirstOrDefault(d => string.Equals("/" + d, p, StringComparison.OrdinalIgnoreCase));
                        if (hit != null) addProbe("/" + hit);
                    }
                    foreach (var d in ftpDiscoveredRoots)
                    {
                        if (isBadAvatar && d.StartsWith("Usb", StringComparison.OrdinalIgnoreCase)) addProbe(d);
                    }
                    foreach (var d in ftpDiscoveredRoots) addProbe(d);
                }
                foreach (var p in preferred) addProbe(p);

                string primaryRoot = isBadAvatar ? "/Usb0" : "/Hdd1";
                bool hadNetworkErrorOnPrimary = false;
                foreach (var root in probeRoots)
                {
                    bool isPrimary = string.Equals(root, primaryRoot, StringComparison.OrdinalIgnoreCase);
                    int maxAttempts = isPrimary ? 2 : 1;
                    for (int attempt = 0; attempt < maxAttempts && !launchIniFound; ++attempt)
                    {
                        try
                        {
                            var data = FtpDownload(root + "/launch.ini", 6000);
                            launchRaw = DecodeTextSmart(data);
                            launchBackupRaw = launchRaw;
                            launchIniFound = true;
                            if (isBadAvatar && !root.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                            {
                                // ABadAvatar / XeUnshackle boots from USB and reads Usb0:\launch.ini;
                                // keep writing launch.ini to /Usb0 even if an older file only existed on /Hdd1.
                                launchFtpPath = "/Usb0/launch.ini";
                                lastLaunchStatus = "launch.ini: " + root + "/launch.ini -> save Usb0";
                            }
                            else
                            {
                                launchFtpPath = root + "/launch.ini";
                                lastLaunchStatus = "launch.ini: " + launchFtpPath;
                            }
                        }
                        catch (WebException wex) when (IsPermanentFtpError(wex))
                        {
                            break;
                        }
                        catch
                        {
                            if (isPrimary && attempt == maxAttempts - 1)
                                hadNetworkErrorOnPrimary = true;
                        }
                    }
                    if (launchIniFound || (isPrimary && hadNetworkErrorOnPrimary)) break;
                }
                if (!launchIniFound)
                {
                    if (hadNetworkErrorOnPrimary)
                    {
                        launchIniDownloadError = true;
                        lastLaunchStatus = "WARNING: failed to read " + launchFtpPath;
                    }
                    else
                    {
                        lastLaunchStatus = "launch.ini: not found (new file will preserve Aurora)";
                    }
                }
            }
            else
            {
                string iniPath = null;
                try
                {
                    foreach (var f in Directory.GetFiles(driveRoot))
                    {
                        if (string.Equals(Path.GetFileName(f), "launch.ini", StringComparison.OrdinalIgnoreCase))
                        {
                            iniPath = f;
                            break;
                        }
                    }
                }
                catch { }
                if (iniPath == null && File.Exists(Path.Combine(driveRoot, "launch.ini")))
                    iniPath = Path.Combine(driveRoot, "launch.ini");

                if (iniPath != null)
                {
                    try
                    {
                        launchRaw = DecodeTextSmart(File.ReadAllBytes(iniPath));
                        launchBackupRaw = launchRaw;
                        launchIniFound = true;
                        lastLaunchStatus = "launch.ini: " + iniPath;
                    }
                    catch
                    {
                        launchIniDownloadError = true;
                        lastLaunchStatus = "WARNING: failed to read " + iniPath;
                    }
                }
                else
                {
                    lastLaunchStatus = "launch.ini: not found on " + driveRoot + " (new file will preserve Aurora)";
                }
            }
        }

        // ----------------------------------------------------------------
        // Instalacion real
        // ----------------------------------------------------------------
        private void RunInstall()
        {
            isInstalling = true;
            btnBack.Enabled = false;
            btnNext.Enabled = false;
            btnCancel.Enabled = false;
            progress.Value = 0;
            if (txtLog != null) txtLog.Clear();
            try
            {
                if (chkBtFwOnly != null && chkBtFwOnly.Checked)
                {
                    Log(T(60));
                    foreach (var d in new[] { "Apps", "Apps/AnyLink 360", "Apps/AnyLink 360/firmware" }) EnsureDir(d);
                    SetProgress(25);
                    string fwOnlyDir = Path.Combine(baseDir, "firmware");
                    if (Directory.Exists(fwOnlyDir))
                    {
                        Log(T(33));
                        foreach (var f in Directory.GetFiles(fwOnlyDir))
                            PutFile(f, "Apps/AnyLink 360/firmware/" + Path.GetFileName(f));
                    }
                    SetProgress(55);
                    if (customBtFirmwares.Count > 0)
                    {
                        foreach (var kv in customBtFirmwares)
                        {
                            Log(Tf(55, kv.Key));
                            PutBytes(kv.Value, "Apps/AnyLink 360/firmware/" + kv.Key);
                        }
                    }
                    if (chkXboxWirelessFw != null && chkXboxWirelessFw.Checked)
                    {
                        InstallXboxWirelessFirmware();
                    }
                    Log(T(61));
                    SetProgress(100);
                    btnNext.Text = T(4);
                    return;
                }

                // Origen seleccionado en el paso 1. GitHub intenta la ultima
                // release (si falla, usa el payload integrado). Local usa
                // directamente los archivos incluidos en el instalador.
                SetProgress(2);
                string githubPlugin = null;
                string githubManager = null;
                string githubVersion = null;
                bool useGitHubSource = (rbSrcGitHub == null || rbSrcGitHub.Checked);
                if (useGitHubSource)
                {
                    TryDownloadLatestFromGitHub(out githubPlugin, out githubManager, out githubVersion);
                }
                else
                {
                    Log(L("Using local files included in the installer (GitHub download skipped).",
                          "Usando los archivos locales incluidos en el instalador (sin descargar de GitHub)."));
                }

                // Verificar que exista el plugin antes de borrar la instalacion anterior.
                string xex = !string.IsNullOrEmpty(githubPlugin)
                    ? githubPlugin
                    : ((rbPP != null && rbPP.Checked)
                        ? Path.Combine(baseDir, "AnyLink360_PeerPressure.xex")
                        : (rbRgh.Checked
                            ? Path.Combine(baseDir, "AnyLink360_RGH.xex")
                            : Path.Combine(baseDir, "AnyLink360_XeUnshackle.xex")));
                if (!File.Exists(xex)) { Log(Tf(25, Path.GetFileName(xex))); return; }

                // SIEMPRE limpiar la configuracion anterior (config/remap/kbm/log)
                // para que el plugin arranque con valores por defecto y no arrastre
                // ajustes que causan fallos (mandos no detectados, bloqueos, etc.).
                // Sin pedir confirmacion.
                CleanOldInstallation();
                Log(T(23));
                SetProgress(10);

                Log(T(24));

                // Carpetas base (incluye nxeart + aurora_assets dentro del Manager para cualquier dash)
                string[] dirs = {
                    "Apps", "Apps/AnyLink 360 Manager", "Apps/AnyLink 360 Manager/aurora_assets",
                    "Apps/AnyLink 360", "Apps/AnyLink 360/firmware"
                };
                foreach (var d in dirs) { EnsureDir(d); }
                SetProgress(18);

                // Quitar conflictos
                if (!(rbPP != null && rbPP.Checked) && chkRemove.Checked && conflicts.Count > 0)
                {
                    RemoveConflicts();
                    Log(Tf(26, conflicts.Count));
                }

                // Plugin
                if (rbPP != null && rbPP.Checked)
                {
                    Log(P(5));
                    EnsureDir("PeerPressure");
                    PutFile(xex, "PeerPressure/AnyLink360.xex");
                }
                else
                {
                    Log(T(27));
                    PutFile(xex, "AnyLink360.xex");
                }
                SetProgress(30);

                // Manager (default.xex + nxeart universal + aurora_assets locales)
                string mgrDirLocal = Path.Combine(baseDir, "Apps", "AnyLink 360 Manager");
                string mgr = !string.IsNullOrEmpty(githubManager)
                    ? githubManager
                    : Path.Combine(mgrDirLocal, "default.xex");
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
                if (customBtFirmwares.Count > 0)
                {
                    foreach (var kv in customBtFirmwares)
                    {
                        Log(Tf(55, kv.Key));
                        PutBytes(kv.Value, "Apps/AnyLink 360/firmware/" + kv.Key);
                    }
                }
                SetProgress(84);

                // Optional Xbox Wireless Adapter firmware downloaded directly from Microsoft
                if (chkXboxWirelessFw != null && chkXboxWirelessFw.Checked)
                {
                    InstallXboxWirelessFirmware();
                }
                SetProgress(92);

                // launch.ini (DashLaunch / XeUnshackle) or pploader.ini (Peer Pressure)
                if (rbPP != null && rbPP.Checked)
                {
                    RegisterPploaderPlugin();
                    Log(P(6));
                }
                else
                {
                    RegisterPlugin();
                    Log(T(34));
                }
                SetProgress(100);
                btnNext.Text = T(4);
                if (rbPP != null && rbPP.Checked)
                {
                    Log("");
                    MessageBox.Show(P(6), T(44), MessageBoxButtons.OK, MessageBoxIcon.Information);
                }
                else if (!useFtp && rbXeu != null && rbXeu.Checked)
                {
                    Log("");
                    Log(T(58));
                    MessageBox.Show(T(58), T(44), MessageBoxButtons.OK, MessageBoxIcon.Information);
                }
            }
            catch (Exception ex)
            {
                Log(Tf(35, ex.Message));
            }
            finally
            {
                isInstalling = false;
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
                // Solo eliminar lineas de plugin (pluginN = ...); nunca comentarios,
                // [Paths] ni botones que mencionen el nombre del plugin por otra razon.
                bool isPluginLine = Regex.IsMatch(l, @"^\s*plugin\s*[1-5]\s*=", RegexOptions.IgnoreCase);
                if (isPluginLine &&
                    (l.IndexOf("UsbdSecPatch.xex", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("hiddriver", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     Regex.IsMatch(l, @"(?:^|[\\/= \t""])xw\.xex(?:[""\s;]|$)", RegexOptions.IgnoreCase) ||
                     Regex.IsMatch(l, @"(?:^|[\\/= \t""])xa\.xex(?:[""\s;]|$)", RegexOptions.IgnoreCase))) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());
        }

        private string DetectAuroraDefaultPath()
        {
            string[] candidates = {
                "Aurora/Aurora.xex",
                "Apps/Aurora/Aurora.xex",
                "AuroraLaunch/Aurora.xex",
                "Dashboard/Aurora/Aurora.xex",
                "Aurora 0.7b/Aurora.xex",
                "Aurora 0.7b.2/Aurora.xex"
            };
            foreach (var rel in candidates)
            {
                string dirRel = Path.GetDirectoryName(rel).Replace('\\', '/');
                if (useFtp)
                {
                    if (FtpFileExists(ftpRootPath + "/" + rel, 4000))
                    {
                        return "Hdd:\\" + rel.Replace('/', '\\');
                    }
                    var entries = FtpListNames(ftpRootPath + "/" + dirRel + "/");
                    if (entries.Any(n => string.Equals(n, "Aurora.xex", StringComparison.OrdinalIgnoreCase)))
                    {
                        return "Hdd:\\" + rel.Replace('/', '\\');
                    }
                }
                else
                {
                    if (File.Exists(Path.Combine(driveRoot, rel.Replace('/', '\\'))))
                    {
                        return "Hdd:\\" + rel.Replace('/', '\\');
                    }
                }
            }
            return null;
        }

        private string PploaderDefaultIni(bool xbdmFound)
        {
            // pploader crea por defecto Plugin1 = xbdm. Si no hay ini,
            // conservamos ese comportamiento y anadimos AnyLink despues.
            return xbdmFound
                ? "[Plugins]\r\nPlugin1 = Hdd:\\PeerPressure\\xbdm.xex\r\n"
                : "";
        }

        private bool AddFtpPploaderTarget(string path, bool existed, string newRaw)
        {
            var target = new PploaderIniTarget { IsFtp = true, Path = path, Existed = existed };
            if (existed)
            {
                try { target.Raw = DecodeTextSmart(FtpDownload(path, 8000)); }
                catch (Exception ex)
                {
                    MessageBox.Show("Could not read pploader.ini on " + path +
                                    ". Nothing was changed.\n\n" + ex.Message,
                        T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
            }
            else
            {
                target.Raw = newRaw ?? "";
            }
            ppIniTargets.Add(target);
            return true;
        }

        private bool AddDrivePploaderTarget(string path, bool existed, string newRaw)
        {
            var target = new PploaderIniTarget { IsFtp = false, Path = path, Existed = existed };
            if (existed)
            {
                try { target.Raw = DecodeTextSmart(File.ReadAllBytes(path)); }
                catch (Exception ex)
                {
                    MessageBox.Show("Could not read pploader.ini on " + path +
                                    ". Nothing was changed.\n\n" + ex.Message,
                        T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
            }
            else
            {
                target.Raw = newRaw ?? "";
            }
            ppIniTargets.Add(target);
            return true;
        }

        private static bool TryFindPploaderSlot(string raw, out int slot)
        {
            slot = 0;
            string[] lines = (raw ?? "").Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
            int header = -1;
            for (int i = 0; i < lines.Length; ++i)
            {
                if (Regex.IsMatch(lines[i], @"^\s*\[\s*Plugins\s*\]\s*$", RegexOptions.IgnoreCase))
                {
                    header = i;
                    break;
                }
            }
            if (header < 0)
            {
                slot = 1;
                return true;
            }

            bool[] occupied = new bool[5];
            int existing = 0;
            for (int i = header + 1; i < lines.Length; ++i)
            {
                if (Regex.IsMatch(lines[i], @"^\s*\[.+\]\s*$")) break;
                var m = Regex.Match(lines[i], @"^\s*Plugin([1-5])\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                if (!m.Success) continue;
                string value = m.Groups[2].Value.Trim();
                int comment = value.IndexOfAny(new[] { ';', '#' });
                if (comment >= 0) value = value.Substring(0, comment).Trim();
                if (value.Length == 0) continue;
                int n = int.Parse(m.Groups[1].Value);
                if (value.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    value.IndexOf("BT360", StringComparison.OrdinalIgnoreCase) >= 0)
                {
                    existing = n;
                    break;
                }
                if (n >= 1 && n <= 5) occupied[n - 1] = true;
            }
            if (existing != 0)
            {
                slot = existing;
                return true;
            }
            for (int i = 0; i < 5; ++i)
            {
                if (!occupied[i])
                {
                    slot = i + 1;
                    return true;
                }
            }
            return false;
        }

        private string BuildPploaderIniContent(string raw, int targetSlot)
        {
            var lines = new List<string>(
                (raw ?? "").Replace("\r\n", "\n").Replace('\r', '\n').Split('\n'));

            // Localizar lineas dentro de secciones [Plugins] antes de quitar
            // duplicados. pploader solo lee claves PluginN dentro de [Plugins].
            bool[] inPlugins = new bool[lines.Count];
            bool inside = false;
            for (int i = 0; i < lines.Count; ++i)
            {
                var headerMatch = Regex.Match(lines[i], @"^\s*\[\s*(.*?)\s*\]\s*$");
                if (headerMatch.Success)
                {
                    inside = string.Equals(headerMatch.Groups[1].Value.Trim(),
                        "Plugins", StringComparison.OrdinalIgnoreCase);
                    continue;
                }
                inPlugins[i] = inside;
            }

            bool[] remove = new bool[lines.Count];
            for (int i = 0; i < lines.Count; ++i)
            {
                if (!inPlugins[i]) continue;
                var m = Regex.Match(lines[i], @"^\s*Plugin[1-5]\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                if (!m.Success) continue;
                string value = m.Groups[1].Value.Trim();
                if (value.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    value.IndexOf("BT360", StringComparison.OrdinalIgnoreCase) >= 0)
                    remove[i] = true;
            }
            for (int i = lines.Count - 1; i >= 0; --i)
            {
                if (remove[i]) lines.RemoveAt(i);
            }

            int header = -1;
            for (int i = 0; i < lines.Count; ++i)
            {
                if (Regex.IsMatch(lines[i], @"^\s*\[\s*Plugins\s*\]\s*$", RegexOptions.IgnoreCase))
                {
                    header = i;
                    break;
                }
            }
            if (header < 0)
            {
                lines.Insert(0, "[Plugins]");
                header = 0;
            }

            int targetIndex = -1;
            bool targetEmpty = true;
            for (int i = header + 1; i < lines.Count; ++i)
            {
                if (Regex.IsMatch(lines[i], @"^\s*\[.+\]\s*$"))
                    break;
                var m = Regex.Match(lines[i], @"^\s*Plugin([1-5])\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                if (!m.Success) continue;
                if (int.Parse(m.Groups[1].Value) != targetSlot) continue;
                targetIndex = i;
                string value = m.Groups[2].Value.Trim();
                int comment = value.IndexOfAny(new[] { ';', '#' });
                if (comment >= 0) value = value.Substring(0, comment).Trim();
                targetEmpty = value.Length == 0;
                break;
            }

            if (targetIndex >= 0 && !targetEmpty)
                throw new InvalidOperationException(P(3));

            string newLine = "Plugin" + targetSlot + " = Hdd:\\PeerPressure\\AnyLink360.xex";
            if (targetIndex >= 0)
            {
                lines[targetIndex] = newLine;
            }
            else
            {
                int sectionEnd = lines.Count;
                for (int i = header + 1; i < lines.Count; ++i)
                {
                    if (Regex.IsMatch(lines[i], @"^\s*\[.+\]\s*$"))
                    {
                        sectionEnd = i;
                        break;
                    }
                }
                int insertAt = header + 1;
                for (int i = header + 1; i < sectionEnd; ++i)
                {
                    if (Regex.IsMatch(lines[i], @"^\s*Plugin[1-5]\s*=", RegexOptions.IgnoreCase))
                        insertAt = i + 1;
                }
                lines.Insert(insertAt, newLine);
            }

            string newRaw = string.Join("\r\n", lines.ToArray());
            if (!newRaw.EndsWith("\r\n", StringComparison.Ordinal)) newRaw += "\r\n";
            return newRaw;
        }

        private bool PreparePeerPressureInstall()
        {
            ppIniTargets.Clear();

            bool pploaderFound;
            bool xbdmFound;
            if (useFtp)
            {
                pploaderFound = false;
                try { pploaderFound = FtpFileExists("/Hdd1/PeerPressure/pploader.xex", 5000); } catch { }
                if (!pploaderFound)
                {
                    MessageBox.Show(P(2), T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }

                bool usbIni = false, hddIni = false;
                xbdmFound = false;
                try
                {
                    usbIni = FtpFileExists("/Usb0/pploader.ini", 4000);
                    hddIni = FtpFileExists("/Hdd1/pploader.ini", 4000);
                    xbdmFound = FtpFileExists("/Hdd1/PeerPressure/xbdm.xex", 4000);
                }
                catch { }

                if (usbIni)
                {
                    if (!AddFtpPploaderTarget("/Usb0/pploader.ini", true, "")) return false;
                }
                if (hddIni)
                {
                    if (!AddFtpPploaderTarget("/Hdd1/pploader.ini", true, "")) return false;
                }
                else
                {
                    if (!AddFtpPploaderTarget("/Hdd1/pploader.ini", false,
                                              PploaderDefaultIni(xbdmFound))) return false;
                }
            }
            else
            {
                pploaderFound = File.Exists(Path.Combine(driveRoot, "PeerPressure", "pploader.xex"));
                if (!pploaderFound)
                {
                    MessageBox.Show(P(2), T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
                xbdmFound = File.Exists(Path.Combine(driveRoot, "PeerPressure", "xbdm.xex"));
                string newHddRaw = PploaderDefaultIni(xbdmFound);
                string selectedIni = Path.Combine(driveRoot, "pploader.ini");
                if (File.Exists(selectedIni))
                {
                    if (!AddDrivePploaderTarget(selectedIni, true, "")) return false;
                }
                else
                {
                    if (!AddDrivePploaderTarget(selectedIni, false, newHddRaw)) return false;
                }

                // pploader prefiere Usb:\pploader.ini. En modo disco el usuario
                // puede tener el HDD y el USB conectados al PC; actualizamos
                // tambien cualquier pploader.ini de otras unidades montadas.
                try
                {
                    string selectedRoot = Path.GetPathRoot(Path.GetFullPath(selectedIni));
                    string systemRoot = Path.GetPathRoot(Environment.SystemDirectory);
                    foreach (var d in DriveInfo.GetDrives())
                    {
                        if (!d.IsReady) continue;
                        if (d.DriveType == DriveType.CDRom || d.DriveType == DriveType.Network) continue;
                        string root = Path.GetPathRoot(d.RootDirectory.FullName);
                        if (string.Equals(root, selectedRoot, StringComparison.OrdinalIgnoreCase)) continue;
                        if (string.Equals(root, systemRoot, StringComparison.OrdinalIgnoreCase)) continue;
                        string extraIni = Path.Combine(d.Name, "pploader.ini");
                        if (!File.Exists(extraIni)) continue;
                        if (!AddDrivePploaderTarget(extraIni, true, "")) return false;
                    }
                }
                catch { }
            }

            if (ppIniTargets.Count == 0)
            {
                MessageBox.Show(P(2), T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return false;
            }

            foreach (var target in ppIniTargets)
            {
                int slot;
                if (!TryFindPploaderSlot(target.Raw, out slot))
                {
                    MessageBox.Show(P(3) + "\n\n" + target.Path, T(44),
                        MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
                target.Slot = slot;
                try
                {
                    target.UpdatedRaw = BuildPploaderIniContent(target.Raw, slot);
                }
                catch (Exception ex)
                {
                    MessageBox.Show(ex.Message + "\n\n" + target.Path, T(44),
                        MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
                if (new UTF8Encoding(false).GetByteCount(target.UpdatedRaw) >= 16384)
                {
                    MessageBox.Show("pploader.ini is too large (limit 16384 bytes). " +
                                    "Reduce comments/entries in:\n\n" + target.Path,
                        T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
            }
            return true;
        }

        private void RegisterPploaderPlugin()
        {
            foreach (var target in ppIniTargets)
            {
                if (target.Slot < 1 || target.Slot > 5) continue;
                string newRaw = target.UpdatedRaw;
                if (string.IsNullOrEmpty(newRaw))
                    newRaw = BuildPploaderIniContent(target.Raw, target.Slot);
                byte[] bytes = new UTF8Encoding(false).GetBytes(newRaw);

                if (target.IsFtp)
                {
                    if (target.Existed)
                        FtpUpload(target.Path + ".bak", new UTF8Encoding(false).GetBytes(target.Raw));
                    FtpUpload(target.Path, bytes);
                }
                else
                {
                    if (target.Existed)
                        File.Copy(target.Path, target.Path + ".bak", true);
                    File.WriteAllBytes(target.Path, bytes);
                }
                Log(Pf(4, target.Slot));
                Log("  pploader.ini: " + target.Path);
            }
        }

        private void RegisterPlugin()
        {
            if (launchIniDownloadError)
            {
                Log(T(62));
                return;
            }

            // 0. Recordar el slot que ya ocupa AnyLink/BT360 para no moverlo de
            //    posicion al reinstalar (el orden de plugins de DashLaunch importa).
            int existingSlot = 0;
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                var sm = Regex.Match(l, @"^\s*plugin\s*([1-5])\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                if (sm.Success &&
                    (sm.Groups[2].Value.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     sm.Groups[2].Value.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0))
                {
                    existingSlot = int.Parse(sm.Groups[1].Value);
                    break;
                }
            }

            // 1. Quitar CUALQUIER entrada existente de plugin1..plugin5 que apunte a
            //    AnyLink360 o BT360.xex sin tocar nunca [Paths] / Default=.
            var keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                bool isPluginSlot = Regex.IsMatch(l, @"^\s*plugin[1-5]\s*=", RegexOptions.IgnoreCase);
                if (isPluginSlot &&
                    (l.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0)) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());

            if (!launchIniFound && !Regex.IsMatch(launchRaw, @"(?im)^\s*Default\s*="))
            {
                string auroraPath = DetectAuroraDefaultPath();
                if (!string.IsNullOrEmpty(auroraPath))
                {
                    launchRaw = "[Paths]\r\nDefault = " + auroraPath + "\r\n\r\n" + launchRaw;
                    Log(Tf(63, auroraPath));
                }
            }

            // 2. Slot objetivo: -1 = auto (slot anterior o primer vacio), 1..5 = manual.
            int target = selectedSlot;
            if (target <= 0) target = existingSlot;
            if (target <= 0)
            {
                for (int i = 1; i <= 5; i++)
                {
                    if (!System.Text.RegularExpressions.Regex.IsMatch(launchRaw, @"(?im)^[ \t]*plugin[ \t]*" + i + @"[ \t]*=[ \t]*[^;\r\n \t]")) { target = i; break; }
                }
            }
            if (target <= 0 || target > 5)
            {
                // Sin slot libre: abortar en vez de escribir un launch.ini sin el
                // plugin (el sintoma era "plugin activo pero sin Bluetooth").
                Log(T(36));
                throw new InvalidOperationException(T(36));
            }

            // 3. Quitar la linea existente del slot elegido (si hay otro plugin).
            keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                if (System.Text.RegularExpressions.Regex.IsMatch(l, @"(?im)^\s*plugin\s*" + target + @"\s*=")) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());

            // 4. Insertar la nueva linea.
            string newLine = "plugin" + target + " = Hdd:\\AnyLink360.xex";
            if (string.IsNullOrEmpty(launchRaw.Trim()))
            {
                launchRaw = "[Plugins]\r\n" + newLine + "\r\n";
            }
            else if (System.Text.RegularExpressions.Regex.IsMatch(launchRaw, @"(?im)^\[Plugins\]"))
            {
                launchRaw = System.Text.RegularExpressions.Regex.Replace(launchRaw, @"(?im)^(\[Plugins\])", "$1\r\n" + newLine);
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
                "AnyLink360_PeerPressure.xex",
                "PeerPressure/AnyLink360.xex", "PeerPressure/AnyLink360_PeerPressure.xex",
                "BT360.xex", "Plugins/BT360.xex"
            };
            string[] cfgFiles = {
                "config.ini", "remap.ini", "kbm.ini", "title_gate.ini", "title_seen.ini",
                "exceptions.ini", "xw.ini", "xw.presets", "xw.settings", "xw.settings.new",
                "AnyLink360.log", "AnyLink360.log.old",
                "manager.log", "manager.log.old", "bt360.ini", "bt360.log",
                "boot.lock", "seen_titles.txt"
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

        private void PutBytes(byte[] data, string rel)
        {
            if (useFtp)
            {
                FtpUpload(ftpRootPath + "/" + rel, data);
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
                File.WriteAllBytes(dst, data);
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
            byte[] payload = new System.Text.UTF8Encoding(false).GetBytes(text);
            if (useFtp)
            {
                if (launchIniFound && !string.IsNullOrEmpty(launchBackupRaw))
                {
                    try { FtpUpload(launchFtpPath + ".bak", new System.Text.UTF8Encoding(false).GetBytes(launchBackupRaw)); } catch { }
                }
                try
                {
                    FtpUpload(launchFtpPath, payload);
                    Log(Tf(56, launchFtpPath));
                    if (rbXeu != null && rbXeu.Checked && launchFtpPath.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                    {
                        try
                        {
                            if (FtpFileExists("/Hdd1/launch.ini", 4000))
                            {
                                try
                                {
                                    byte[] hddOld = FtpDownload("/Hdd1/launch.ini", 6000);
                                    if (hddOld != null && hddOld.Length > 0)
                                    {
                                        FtpUpload("/Hdd1/launch.ini.bak", hddOld);
                                    }
                                }
                                catch { }
                            }
                            FtpUpload("/Hdd1/launch.ini", payload);
                            Log(Tf(56, "/Hdd1/launch.ini"));
                        }
                        catch { }
                    }
                }
                catch when (rbXeu != null && rbXeu.Checked && launchFtpPath.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                {
                    // ABadAvatar lee launch.ini de Usb0:. Si tampoco se puede
                    // escribir en Hdd1:, abortar: instalar "en silencio" sin
                    // plugin dejaria el Bluetooth apagado sin explicacion.
                    FtpUpload("/Hdd1/launch.ini", payload);
                    Log(Tf(57, launchFtpPath));
                }
            }
            else
            {
                string target = Path.Combine(driveRoot, "launch.ini");
                if (launchIniFound && !string.IsNullOrEmpty(launchBackupRaw))
                {
                    try { File.WriteAllText(target + ".bak", launchBackupRaw, new System.Text.UTF8Encoding(false)); } catch { }
                }
                File.WriteAllText(target, text, new System.Text.UTF8Encoding(false));
                Log(Tf(56, target));
            }
        }

        private FtpWebRequest MakeFtp(string path, string method, bool passive, int timeoutMs = 15000)
        {
#pragma warning disable SYSLIB0014
            string normPath = (path ?? "/").Replace('\\', '/');
            if (!normPath.StartsWith("/")) normPath = "/" + normPath;
            var req = (FtpWebRequest)WebRequest.Create("ftp://" + ftpHost + normPath);
#pragma warning restore SYSLIB0014
            req.Credentials = new NetworkCredential(ftpUser, ftpPass);
            req.Method = method;
            req.UseBinary = true;
            req.UsePassive = passive;
            req.KeepAlive = false;
            req.Proxy = null;
            req.Timeout = timeoutMs;
            req.ReadWriteTimeout = timeoutMs;
            return req;
        }

        private static bool IsPermanentFtpError(WebException wex)
        {
            var resp = wex.Response as FtpWebResponse;
            if (resp == null) return false;
            return resp.StatusCode == FtpStatusCode.NotLoggedIn ||
                   resp.StatusCode == FtpStatusCode.ActionNotTakenFileUnavailable;
        }

        private T FtpWithPassiveFallback<T>(Func<bool, T> op)
        {
            try
            {
                return op(ftpUsePassive);
            }
            catch (WebException wex) when (!IsPermanentFtpError(wex))
            {
                bool alt = !ftpUsePassive;
                T res = op(alt);
                ftpUsePassive = alt;
                return res;
            }
        }

        private void FtpUpload(string path, byte[] data)
        {
            FtpWithPassiveFallback(passive =>
            {
                var req = MakeFtp(path, WebRequestMethods.Ftp.UploadFile, passive);
                req.ContentLength = data.Length;
                using (var s = req.GetRequestStream()) s.Write(data, 0, data.Length);
                using (var r = (FtpWebResponse)req.GetResponse()) { }
                return true;
            });
        }

        private byte[] FtpDownload(string path, int timeoutMs = 15000)
        {
            return FtpWithPassiveFallback(passive =>
            {
                var req = MakeFtp(path, WebRequestMethods.Ftp.DownloadFile, passive, timeoutMs);
                using (var resp = (FtpWebResponse)req.GetResponse())
                using (var ms = new MemoryStream())
                {
                    resp.GetResponseStream().CopyTo(ms);
                    return ms.ToArray();
                }
            });
        }

        private void FtpTestConnection(int timeoutMs = 6000)
        {
            var req = MakeFtp("/", WebRequestMethods.Ftp.PrintWorkingDirectory, ftpUsePassive, timeoutMs);
            using (var resp = (FtpWebResponse)req.GetResponse()) { }
        }

        private bool FtpFileExists(string path, int timeoutMs = 4000)
        {
            try
            {
                var req = MakeFtp(path, WebRequestMethods.Ftp.GetFileSize, ftpUsePassive, timeoutMs);
                using (var resp = (FtpWebResponse)req.GetResponse()) { return true; }
            }
            catch { return false; }
        }

        private static string ParseFtpListName(string line)
        {
            if (string.IsNullOrWhiteSpace(line)) return "";
            string s = line.Trim();
            if (Regex.IsMatch(s, @"^total\s+\d+$", RegexOptions.IgnoreCase)) return "";
            var unixMatch = Regex.Match(s, @"^[drwx\-lbcps]{10}\s+\d+\s+\S+\s+\S+\s+\d+\s+[A-Za-z]{3}\s+\d{1,2}\s+(?:\d{4}|\d{1,2}:\d{2})\s+(.+)$");
            if (unixMatch.Success)
            {
                s = unixMatch.Groups[1].Value.Trim();
            }
            else
            {
                var dosMatch = Regex.Match(s, @"^\d{2}-\d{2}-\d{2,4}\s+\d{2}:\d{2}(?:AM|PM)?\s+(?:<DIR>|\d+)\s+(.+)$", RegexOptions.IgnoreCase);
                if (dosMatch.Success) s = dosMatch.Groups[1].Value.Trim();
            }
            s = s.TrimEnd('/').Replace('\\', '/');
            int slash = s.LastIndexOf('/');
            if (slash >= 0) s = s.Substring(slash + 1);
            if (s.Length == 0 || s == "." || s == "..") return "";
            return s;
        }

        private List<string> FtpListNamesStrict(string dirPath, int timeoutMs = 8000)
        {
            return FtpWithPassiveFallback(passive =>
            {
                var names = new List<string>();
                var req = MakeFtp(dirPath, WebRequestMethods.Ftp.ListDirectory, passive, timeoutMs);
                using (var resp = (FtpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream()))
                {
                    string line;
                    while ((line = sr.ReadLine()) != null)
                    {
                        string clean = ParseFtpListName(line);
                        if (clean.Length == 0) continue;
                        names.Add(clean);
                    }
                }
                return names;
            });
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

        private List<string> FtpListNames(string dirPath, int timeoutMs = 8000)
        {
            try
            {
                return FtpListNamesStrict(dirPath, timeoutMs);
            }
            catch
            {
                return new List<string>();
            }
        }

        private void FtpCommand(string path, string method)
        {
            FtpWithPassiveFallback(passive =>
            {
                var req = MakeFtp(path, method, passive);
                using (var r = (FtpWebResponse)req.GetResponse()) { }
                return true;
            });
        }

        private void FtpDeleteFile(string path)
        {
            try
            {
                FtpWithPassiveFallback(passive =>
                {
                    var req = MakeFtp(path, WebRequestMethods.Ftp.DeleteFile, passive);
                    using (var r = (FtpWebResponse)req.GetResponse()) { }
                    return true;
                });
            }
            catch { }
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

    internal sealed class BtAdapterEntry
    {
        public string Vid;
        public string Pid;
        public string Name;
        public string Manufacturer;
        public string InfPath;
        public string Provider;
        public bool Connected;
        public override string ToString()
        {
            string tag = Connected ? "[CONNECTED] " : "[SAVED] ";
            return tag + Name + " (VID:" + Vid.ToUpperInvariant() + " PID:" + Pid.ToUpperInvariant() + ")";
        }
    }

    internal sealed class BtFirmwareDialog : Form
    {
        private readonly Color Bg = Color.FromArgb(24, 26, 32);
        private readonly Color Card = Color.FromArgb(34, 38, 48);
        private readonly Color Green = Color.FromArgb(16, 185, 129);
        private readonly Color Amber = Color.FromArgb(245, 158, 11);

        private readonly Dictionary<string, byte[]> targetMap;
        private readonly bool es;
        private ComboBox cmbAdapters, cmbRtlChip;
        private TextBox txtVid, txtPid;
        private ListBox lstQueued;
        private Label lblStatus;
        private readonly List<BtAdapterEntry> adapters = new List<BtAdapterEntry>();

        private static readonly string[] kRtlChips = new[] {
            "Auto", "rtl8761bu", "rtl8761b", "rtl8761a", "rtl8761cu",
            "rtl8821c", "rtl8821a", "rtl8822b", "rtl8822cu",
            "rtl8723b", "rtl8723d", "rtl8851bu", "rtl8852au", "rtl8852bu", "rtl8852cu"
        };

        private static readonly Dictionary<string, string> kKnownRtlChipByVidPid = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { "0BDA:8771", "rtl8761bu" }, { "0BDA:A725", "rtl8761bu" }, { "0BDA:A729", "rtl8761bu" },
            { "0BDA:8761", "rtl8761bu" }, { "2550:8761", "rtl8761bu" }, { "2357:0604", "rtl8761bu" },
            { "2357:0605", "rtl8761bu" }, { "37AD:0600", "rtl8761bu" }, { "0B05:190E", "rtl8761bu" },
            { "0BDA:8760", "rtl8761a" },  { "0BDA:B00A", "rtl8821c" },  { "0BDA:C820", "rtl8821c" },
            { "0BDA:B00C", "rtl8822cu" }, { "0BDA:B85B", "rtl8852bu" }, { "0BDA:4852", "rtl8852au" }
        };

        private string L(string enText, string esText) { return es ? esText : enText; }

        public BtFirmwareDialog(Dictionary<string, byte[]> queue, bool isSpanish)
        {
            targetMap = queue;
            es = isSpanish;
            Text = L("Bluetooth Dongle Firmware Tool", "Herramienta de Firmware para Dongle Bluetooth");
            Size = new Size(640, 515);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            BackColor = Bg;
            ForeColor = Color.White;
            Font = new Font("Segoe UI", 9.2f);

            BuildUi();
            ScanPcAdapters();
            RefreshQueueList();
        }

        private void BuildUi()
        {
            var lblHeader = new Label
            {
                Text = L(
                    "Plug your Bluetooth dongle into this PC first to extract its Windows driver firmware, or download it from the internet.",
                    "Conecta primero tu dongle Bluetooth a este PC para extraer su firmware de Windows, o descargalo desde internet."),
                Location = new Point(16, 12), Size = new Size(592, 38), ForeColor = Color.LightGray
            };

            var lblPick = new Label
            {
                Text = L("USB Bluetooth adapters detected on this PC:", "Adaptadores USB Bluetooth detectados en este PC:"),
                Location = new Point(16, 56), AutoSize = true, Font = new Font("Segoe UI", 9.5f, FontStyle.Bold)
            };

            cmbAdapters = new ComboBox
            {
                Location = new Point(16, 80), Width = 485, DropDownStyle = ComboBoxStyle.DropDownList,
                BackColor = Card, ForeColor = Color.White, FlatStyle = FlatStyle.Flat
            };
            cmbAdapters.SelectedIndexChanged += (s, e) => OnAdapterChanged();

            var btnRefresh = new Button
            {
                Text = L("Refresh", "Actualizar"), Location = new Point(510, 79), Width = 98, Height = 28,
                BackColor = Color.FromArgb(45, 52, 66), ForeColor = Color.White, FlatStyle = FlatStyle.Flat, Cursor = Cursors.Hand
            };
            btnRefresh.Click += (s, e) => ScanPcAdapters();

            var lblVid = new Label { Text = "VID (hex):", Location = new Point(16, 118), AutoSize = true };
            txtVid = new TextBox { Location = new Point(84, 115), Width = 68, BackColor = Card, ForeColor = Color.White, BorderStyle = BorderStyle.FixedSingle };
            var lblPid = new Label { Text = "PID (hex):", Location = new Point(168, 118), AutoSize = true };
            txtPid = new TextBox { Location = new Point(236, 115), Width = 68, BackColor = Card, ForeColor = Color.White, BorderStyle = BorderStyle.FixedSingle };
            var lblChip = new Label { Text = L("Realtek chip:", "Chip Realtek:"), Location = new Point(320, 118), AutoSize = true };
            cmbRtlChip = new ComboBox
            {
                Location = new Point(410, 114), Width = 198, DropDownStyle = ComboBoxStyle.DropDownList,
                BackColor = Card, ForeColor = Color.White, FlatStyle = FlatStyle.Flat
            };
            cmbRtlChip.Items.AddRange(kRtlChips);
            cmbRtlChip.SelectedIndex = 0;

            var btnExtract = new Button
            {
                Text = L("1. Extract from PC (Windows DriverStore)", "1. Extraer desde este PC (Windows)"),
                Location = new Point(16, 152), Width = 290, Height = 34,
                BackColor = Green, ForeColor = Color.Black, FlatStyle = FlatStyle.Flat,
                Font = new Font("Segoe UI", 9f, FontStyle.Bold), Cursor = Cursors.Hand
            };
            btnExtract.Click += (s, e) => DoExtractFromPc();

            var btnDownload = new Button
            {
                Text = L("2. Download from Internet", "2. Descargar de Internet"),
                Location = new Point(318, 152), Width = 290, Height = 34,
                BackColor = Color.FromArgb(37, 99, 235), ForeColor = Color.White, FlatStyle = FlatStyle.Flat,
                Font = new Font("Segoe UI", 9f, FontStyle.Bold), Cursor = Cursors.Hand
            };
            btnDownload.Click += (s, e) => DoDownloadFromInternet();

            var btnBrowse = new Button
            {
                Text = L("3. Select local firmware file (.hcd / .bin / .dat)...", "3. Seleccionar archivo local (.hcd / .bin / .dat)..."),
                Location = new Point(16, 194), Width = 592, Height = 30,
                BackColor = Card, ForeColor = Amber, FlatStyle = FlatStyle.Flat, Cursor = Cursors.Hand
            };
            btnBrowse.Click += (s, e) => DoBrowseLocalFile();

            lblStatus = new Label
            {
                Location = new Point(16, 232), Size = new Size(592, 54), ForeColor = Color.LightGray,
                BorderStyle = BorderStyle.FixedSingle, BackColor = Card, Padding = new Padding(6)
            };

            var lblQueueTitle = new Label
            {
                Text = L("Firmware files queued for installation on Xbox 360:", "Archivos de firmware listos para instalar en la Xbox 360:"),
                Location = new Point(16, 294), AutoSize = true
            };
            lstQueued = new ListBox
            {
                Location = new Point(16, 316), Size = new Size(592, 102),
                BackColor = Card, ForeColor = Color.White, BorderStyle = BorderStyle.FixedSingle
            };

            var btnClear = new Button
            {
                Text = L("Clear list", "Limpiar lista"), Location = new Point(16, 430), Width = 120, Height = 34,
                BackColor = Color.FromArgb(60, 26, 26), ForeColor = Color.White, FlatStyle = FlatStyle.Flat, Cursor = Cursors.Hand
            };
            btnClear.Click += (s, e) => { targetMap.Clear(); RefreshQueueList(); SetStatus(L("Queue cleared.", "Lista limpiada."), Color.LightGray); };

            var btnDone = new Button
            {
                Text = L("Done", "Listo"), Location = new Point(498, 430), Width = 110, Height = 34,
                BackColor = Green, ForeColor = Color.Black, FlatStyle = FlatStyle.Flat,
                Font = new Font("Segoe UI", 9.5f, FontStyle.Bold), Cursor = Cursors.Hand
            };
            btnDone.Click += (s, e) => { DialogResult = DialogResult.OK; Close(); };

            Controls.AddRange(new Control[] {
                lblHeader, lblPick, cmbAdapters, btnRefresh,
                lblVid, txtVid, lblPid, txtPid, lblChip, cmbRtlChip,
                btnExtract, btnDownload, btnBrowse, lblStatus,
                lblQueueTitle, lstQueued, btnClear, btnDone
            });
        }

        private void SetStatus(string text, Color color)
        {
            lblStatus.ForeColor = color;
            lblStatus.Text = text;
            Application.DoEvents();
        }

        private void RefreshQueueList()
        {
            lstQueued.Items.Clear();
            if (targetMap.Count == 0)
            {
                lstQueued.Items.Add(L("(none queued yet)", "(ninguno en cola todavia)"));
            }
            else
            {
                foreach (var kv in targetMap)
                    lstQueued.Items.Add(kv.Key + "   (" + kv.Value.Length + " bytes)");
            }
        }

        private bool TryReadVidPid(out string vid, out string pid)
        {
            vid = (txtVid.Text ?? "").Trim().ToLowerInvariant();
            pid = (txtPid.Text ?? "").Trim().ToLowerInvariant();
            if (!Regex.IsMatch(vid, "^[0-9a-f]{4}$") || !Regex.IsMatch(pid, "^[0-9a-f]{4}$"))
            {
                SetStatus(L("Enter valid 4-digit hex VID and PID (example: 0a5c and 21e8).", "Introduce VID y PID hexadecimales validos de 4 digitos (ej. 0a5c y 21e8)."), Amber);
                return false;
            }
            return true;
        }

        // SetupAPI para saber cuales adaptadores estan fisicamente conectados ahora
        [DllImport("setupapi.dll", CharSet = CharSet.Auto, SetLastError = true)]
        private static extern IntPtr SetupDiGetClassDevs(IntPtr ClassGuid, string Enumerator, IntPtr hwndParent, uint Flags);

        [DllImport("setupapi.dll", SetLastError = true)]
        private static extern bool SetupDiEnumDeviceInfo(IntPtr DeviceInfoSet, uint MemberIndex, ref SP_DEVINFO_DATA DeviceInfoData);

        [DllImport("setupapi.dll", CharSet = CharSet.Auto, SetLastError = true)]
        private static extern bool SetupDiGetDeviceInstanceId(IntPtr DeviceInfoSet, ref SP_DEVINFO_DATA DeviceInfoData, StringBuilder DeviceInstanceId, int DeviceInstanceIdSize, out int RequiredSize);

        [DllImport("setupapi.dll", SetLastError = true)]
        private static extern bool SetupDiDestroyDeviceInfoList(IntPtr DeviceInfoSet);

        [StructLayout(LayoutKind.Sequential)]
        private struct SP_DEVINFO_DATA
        {
            public uint cbSize;
            public Guid ClassGuid;
            public uint DevInst;
            public IntPtr Reserved;
        }

        private static HashSet<string> GetConnectedUsbInstanceIds()
        {
            var set = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            const uint DIGCF_PRESENT = 0x02;
            const uint DIGCF_ALLCLASSES = 0x04;
            IntPtr devInfo = SetupDiGetClassDevs(IntPtr.Zero, "USB", IntPtr.Zero, DIGCF_PRESENT | DIGCF_ALLCLASSES);
            if (devInfo == IntPtr.Zero || devInfo == new IntPtr(-1)) return set;
            try
            {
                var data = new SP_DEVINFO_DATA { cbSize = (uint)Marshal.SizeOf(typeof(SP_DEVINFO_DATA)) };
                var sb = new StringBuilder(512);
                for (uint i = 0; SetupDiEnumDeviceInfo(devInfo, i, ref data); i++)
                {
                    sb.Clear();
                    int req;
                    if (SetupDiGetDeviceInstanceId(devInfo, ref data, sb, sb.Capacity, out req))
                        set.Add(sb.ToString());
                }
            }
            catch { }
            finally { SetupDiDestroyDeviceInfoList(devInfo); }
            return set;
        }

        private void ScanPcAdapters()
        {
            adapters.Clear();
            cmbAdapters.Items.Clear();
            var present = GetConnectedUsbInstanceIds();
            const string btClassGuid = "{e0cbf06c-cd8b-4647-bb8a-263b43f0f974}";

            try
            {
                using (var usbKey = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Enum\USB"))
                {
                    if (usbKey != null)
                    {
                        foreach (var devSubName in usbKey.GetSubKeyNames())
                        {
                            var m = Regex.Match(devSubName, @"^VID_([0-9A-Fa-f]{4})&PID_([0-9A-Fa-f]{4})(?:&MI_[0-9A-Fa-f]{2})?$");
                            if (!m.Success) continue;
                            string vid = m.Groups[1].Value.ToLowerInvariant();
                            string pid = m.Groups[2].Value.ToLowerInvariant();
                            using (var devKey = usbKey.OpenSubKey(devSubName))
                            {
                                if (devKey == null) continue;
                                foreach (var instName in devKey.GetSubKeyNames())
                                {
                                    using (var instKey = devKey.OpenSubKey(instName))
                                    {
                                        if (instKey == null) continue;
                                        string cg = (instKey.GetValue("ClassGUID") as string) ?? "";
                                        if (!string.Equals(cg, btClassGuid, StringComparison.OrdinalIgnoreCase)) continue;

                                        string fullId = "USB\\" + devSubName + "\\" + instName;
                                        bool isConn = present.Contains(fullId);
                                        string friendly = (instKey.GetValue("FriendlyName") as string)
                                            ?? (instKey.GetValue("DeviceDesc") as string)
                                            ?? ("USB Bluetooth " + vid + ":" + pid);
                                        int semi = friendly.LastIndexOf(';');
                                        if (semi >= 0 && semi + 1 < friendly.Length) friendly = friendly.Substring(semi + 1);
                                        string mfg = (instKey.GetValue("Mfg") as string) ?? "";
                                        int mSemi = mfg.LastIndexOf(';');
                                        if (mSemi >= 0 && mSemi + 1 < mfg.Length) mfg = mfg.Substring(mSemi + 1);

                                        string drvSub = (instKey.GetValue("Driver") as string) ?? "";
                                        string infPath = "", provider = "";
                                        if (!string.IsNullOrEmpty(drvSub))
                                        {
                                            using (var clsKey = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Class\" + drvSub))
                                            {
                                                if (clsKey != null)
                                                {
                                                    infPath = (clsKey.GetValue("InfPath") as string) ?? "";
                                                    provider = (clsKey.GetValue("ProviderName") as string) ?? "";
                                                    string drvDesc = (clsKey.GetValue("DriverDesc") as string) ?? "";
                                                    if (!string.IsNullOrEmpty(drvDesc)) friendly = drvDesc;
                                                }
                                            }
                                        }

                                        // Evitar duplicados por mismo VID:PID (prioriza conectado)
                                        var existing = adapters.FirstOrDefault(a => a.Vid == vid && a.Pid == pid);
                                        if (existing != null)
                                        {
                                            if (isConn && !existing.Connected)
                                            {
                                                existing.Connected = true;
                                                existing.InfPath = string.IsNullOrEmpty(infPath) ? existing.InfPath : infPath;
                                                existing.Provider = string.IsNullOrEmpty(provider) ? existing.Provider : provider;
                                            }
                                            continue;
                                        }

                                        adapters.Add(new BtAdapterEntry
                                        {
                                            Vid = vid, Pid = pid, Name = friendly.Trim(), Manufacturer = mfg.Trim(),
                                            InfPath = infPath.Trim(), Provider = provider.Trim(), Connected = isConn
                                        });
                                    }
                                }
                            }
                        }
                    }
                }
            }
            catch { }

            adapters.Sort((a, b) => b.Connected.CompareTo(a.Connected));
            foreach (var a in adapters) cmbAdapters.Items.Add(a);
            if (cmbAdapters.Items.Count > 0)
            {
                cmbAdapters.SelectedIndex = 0;
                SetStatus(L("Select your adapter and click Extract from PC or Download from Internet.", "Selecciona tu adaptador y pulsa Extraer desde PC o Descargar de Internet."), Color.LightGray);
            }
            else
            {
                SetStatus(L("No USB Bluetooth adapter found in Windows yet. Plug it into PC and click Refresh, or enter VID/PID manually.", "No se encontro ningun adaptador USB Bluetooth en Windows. Conectalo al PC y pulsa Actualizar, o escribe VID/PID a mano."), Amber);
            }
        }

        private void OnAdapterChanged()
        {
            var a = cmbAdapters.SelectedItem as BtAdapterEntry;
            if (a == null) return;
            txtVid.Text = a.Vid.ToUpperInvariant();
            txtPid.Text = a.Pid.ToUpperInvariant();
        }

        private static bool IsValidRealtekEpatch(byte[] data, out bool isRtbCoreV2)
        {
            isRtbCoreV2 = false;
            if (data == null || data.Length < 14) return false;
            string hdr = Encoding.ASCII.GetString(data, 0, 8);
            if (hdr == "RTBTCore") { isRtbCoreV2 = true; return false; }
            return hdr == "Realtech";
        }

        private static bool IsValidBroadcomHcd(byte[] data)
        {
            if (data == null || data.Length < 10) return false;
            int off = 0, frames = 0;
            while (off + 3 <= data.Length && frames < 16)
            {
                ushort op = (ushort)(data[off] | (data[off + 1] << 8));
                byte len = data[off + 2];
                if (frames == 0 && (op & 0xFC00) != 0xFC00) return false;
                off += 3 + len;
                if (off > data.Length) return false;
                frames++;
            }
            return frames >= 2;
        }

        private static List<string> FindDriverStoreDirs(string vid, string pid, string infPathHint)
        {
            var dirs = new List<string>();
            string repoDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "System32", "DriverStore", "FileRepository");
            string needle = ("VID_" + vid + "&PID_" + pid).ToUpperInvariant();

            if (!string.IsNullOrEmpty(infPathHint) && !infPathHint.Equals("bth.inf", StringComparison.OrdinalIgnoreCase))
            {
                try
                {
                    string infFull = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "INF", infPathHint);
                    if (File.Exists(infFull))
                    {
                        string content = ReadTextAutoEncoding(infFull);
                        // Buscar el .inf original en FileRepository con texto coincidente o por nombre base
                        if (Directory.Exists(repoDir))
                        {
                            foreach (var d in Directory.GetDirectories(repoDir))
                            {
                                foreach (var f in Directory.GetFiles(d, "*.inf"))
                                {
                                    string dc = ReadTextAutoEncoding(f);
                                    if (dc.IndexOf(needle, StringComparison.OrdinalIgnoreCase) >= 0)
                                    {
                                        if (!dirs.Contains(d)) dirs.Add(d);
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                catch { }
            }

            if (dirs.Count == 0 && Directory.Exists(repoDir))
            {
                try
                {
                    foreach (var d in Directory.GetDirectories(repoDir))
                    {
                        foreach (var f in Directory.GetFiles(d, "*.inf"))
                        {
                            string dc = ReadTextAutoEncoding(f);
                            if (dc.IndexOf(needle, StringComparison.OrdinalIgnoreCase) >= 0)
                            {
                                if (!dirs.Contains(d)) dirs.Add(d);
                                break;
                            }
                        }
                    }
                }
                catch { }
            }
            return dirs;
        }

        private static string ReadTextAutoEncoding(string path)
        {
            byte[] raw = File.ReadAllBytes(path);
            if (raw.Length >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
                return Encoding.Unicode.GetString(raw, 2, raw.Length - 2);
            return Encoding.UTF8.GetString(raw);
        }

        private string DetectRealtekChipHint(string vid, string pid, List<string> dsDirs)
        {
            string known;
            if (kKnownRtlChipByVidPid.TryGetValue(vid + ":" + pid, out known))
                return known;

            string needle = ("VID_" + vid + "&PID_" + pid).ToUpperInvariant();
            foreach (var d in dsDirs)
            {
                foreach (var inf in Directory.GetFiles(d, "*.inf"))
                {
                    foreach (var line in ReadTextAutoEncoding(inf).Split('\n'))
                    {
                        if (line.IndexOf(needle, StringComparison.OrdinalIgnoreCase) < 0) continue;
                        var m = Regex.Match(line, @"(8761[a-z]{0,2}|8821[a-z]{0,2}|8822[a-z]{0,2}|8723[a-z]{0,2}|8851[a-z]{0,2}|8852[a-z]{0,2}|8922[a-z]{0,2})", RegexOptions.IgnoreCase);
                        if (m.Success)
                        {
                            string tok = m.Groups[1].Value.ToLowerInvariant();
                            if (tok == "8821ce" || tok == "8821cu") return "rtl8821c";
                            if (tok == "8822ce" || tok == "8822c") return "rtl8822cu";
                            if (tok == "8822be") return "rtl8822b";
                            if (tok == "8761buv") return "rtl8761bu";
                            return "rtl" + tok;
                        }
                    }
                }
            }
            return null;
        }

        private void DoExtractFromPc()
        {
            string vid, pid;
            if (!TryReadVidPid(out vid, out pid)) return;

            var sel = adapters.FirstOrDefault(a => a.Vid == vid && a.Pid == pid) ?? (cmbAdapters.SelectedItem as BtAdapterEntry);
            string prov = sel != null ? (sel.Provider + " " + sel.Manufacturer + " " + sel.Name) : "";
            string infHint = sel != null ? sel.InfPath : "";

            if (vid == "0a12" || vid == "33fa" ||
                prov.IndexOf("Cambridge Silicon Radio", StringComparison.OrdinalIgnoreCase) >= 0 ||
                prov.IndexOf("Barrot", StringComparison.OrdinalIgnoreCase) >= 0)
            {
                SetStatus(L("CSR (0A12) / Barrot (33FA) adapters have firmware in ROM and do NOT need any extra firmware file.", "Los adaptadores CSR (0A12) / Barrot (33FA) llevan el firmware en ROM y NO necesitan archivo extra."), Green);
                return;
            }

            SetStatus(L("Searching Windows DriverStore for adapter firmware...", "Buscando firmware del adaptador en Windows DriverStore..."), Color.LightGray);
            var dirs = FindDriverStoreDirs(vid, pid, infHint);

            // 1. Buscar .hcd (Broadcom) en DriverStore o System32\drivers
            var hcdSearch = new List<string>(dirs);
            hcdSearch.Add(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "System32", "drivers"));
            foreach (var dir in hcdSearch)
            {
                if (!Directory.Exists(dir)) continue;
                try
                {
                    foreach (var f in Directory.GetFiles(dir, "*.hcd", SearchOption.TopDirectoryOnly))
                    {
                        string fn = Path.GetFileName(f);
                        bool matchesVidPid = fn.IndexOf(vid, StringComparison.OrdinalIgnoreCase) >= 0 && fn.IndexOf(pid, StringComparison.OrdinalIgnoreCase) >= 0;
                        if (matchesVidPid || dirs.Contains(dir))
                        {
                            byte[] bytes = File.ReadAllBytes(f);
                            if (IsValidBroadcomHcd(bytes))
                            {
                                string dstName = "bt_" + vid + "_" + pid + ".hcd";
                                targetMap[dstName] = bytes;
                                RefreshQueueList();
                                SetStatus(L("Extracted Broadcom firmware from PC: ", "Firmware Broadcom extraido del PC: ") + fn + " -> " + dstName, Green);
                                return;
                            }
                        }
                    }
                }
                catch { }
            }

            // 2. Buscar Realtek .dat / rtl*_fw* en DriverStore
            string chipHint = DetectRealtekChipHint(vid, pid, dirs);
            string chipNum = chipHint != null ? chipHint.Replace("rtl", "").Substring(0, Math.Min(5, chipHint.Replace("rtl", "").Length)) : "";
            foreach (var dir in dirs)
            {
                if (!Directory.Exists(dir)) continue;
                var candidates = new List<string>();
                try
                {
                    candidates.AddRange(Directory.GetFiles(dir, "*.dat"));
                    candidates.AddRange(Directory.GetFiles(dir, "rtl*_fw*"));
                }
                catch { }
                // Ordenar por coincidencia con el chip del INF
                candidates = candidates.OrderByDescending(p => !string.IsNullOrEmpty(chipNum) && Path.GetFileName(p).IndexOf(chipNum, StringComparison.OrdinalIgnoreCase) >= 0).ToList();

                bool sawRtbV2 = false;
                foreach (var f in candidates)
                {
                    try
                    {
                        byte[] bytes = File.ReadAllBytes(f);
                        bool isV2;
                        if (IsValidRealtekEpatch(bytes, out isV2))
                        {
                            string dstFw = "bt_" + vid + "_" + pid + "_fw.bin";
                            targetMap[dstFw] = bytes;
                            // Buscar posible archivo config
                            string cfgMatch = Directory.GetFiles(dir, "*config*").FirstOrDefault(c =>
                                string.IsNullOrEmpty(chipNum) || Path.GetFileName(c).IndexOf(chipNum, StringComparison.OrdinalIgnoreCase) >= 0);
                            if (!string.IsNullOrEmpty(cfgMatch))
                            {
                                byte[] cfgBytes = File.ReadAllBytes(cfgMatch);
                                if (cfgBytes.Length > 0 && cfgBytes.Length <= 256)
                                    targetMap["bt_" + vid + "_" + pid + "_config.bin"] = cfgBytes;
                            }
                            RefreshQueueList();
                            SetStatus(L("Extracted Realtek firmware from PC: ", "Firmware Realtek extraido del PC: ") + Path.GetFileName(f) + " -> " + dstFw, Green);
                            return;
                        }
                        if (isV2) sawRtbV2 = true;
                    }
                    catch { }
                }
                if (sawRtbV2)
                {
                    SetStatus(L("Windows driver uses RTBTCore v2 format (unsupported on 360). Try '2. Download from Internet' instead.", "El driver de Windows usa formato RTBTCore v2. Usa el boton '2. Descargar de Internet'."), Amber);
                    return;
                }
            }

            SetStatus(L("Windows is using a generic driver (no firmware file found on disk). Click '2. Download from Internet' instead.", "Windows usa el driver generico y no hay archivo de firmware en disco. Usa '2. Descargar de Internet'."), Amber);
        }

        private void DoDownloadFromInternet()
        {
            string vid, pid;
            if (!TryReadVidPid(out vid, out pid)) return;

            var sel = adapters.FirstOrDefault(a => a.Vid == vid && a.Pid == pid) ?? (cmbAdapters.SelectedItem as BtAdapterEntry);
            string prov = sel != null ? (sel.Provider + " " + sel.Manufacturer + " " + sel.Name) : "";

            if (vid == "0a12" || vid == "33fa" ||
                prov.IndexOf("Cambridge Silicon Radio", StringComparison.OrdinalIgnoreCase) >= 0 ||
                prov.IndexOf("Barrot", StringComparison.OrdinalIgnoreCase) >= 0)
            {
                SetStatus(L("CSR (0A12) / Barrot (33FA) adapters use internal ROM and do NOT require external firmware.", "Los adaptadores CSR (0A12) / Barrot (33FA) usan ROM interna y NO requieren firmware externo."), Green);
                return;
            }

            SetStatus(L("Downloading firmware from official repositories...", "Descargando firmware desde repositorios oficiales..."), Color.LightGray);
            using (var http = new HttpClient { Timeout = TimeSpan.FromSeconds(20) })
            {
                http.DefaultRequestHeaders.UserAgent.ParseAdd("AnyLink360-Installer");
                string selectedChip = (cmbRtlChip.SelectedItem as string) ?? "Auto";

                // 1. Si parece Broadcom o usuario eligio Auto con VID Broadcom/Belkin/Dell/ASUS/TPLink Broadcom
                bool tryBroadcom = selectedChip == "Auto" && (vid == "0a5c" || vid == "0b05" || vid == "050d" || vid == "413c" || vid == "2001" ||
                    prov.IndexOf("Broadcom", StringComparison.OrdinalIgnoreCase) >= 0);

                if (tryBroadcom)
                {
                    string[] brcmPrefixes = { "BCM20702A1", "BCM20702A0", "BCM43142A0", "BCM20703A1", "BCM20702B0" };
                    foreach (var pfx in brcmPrefixes)
                    {
                        string url = "https://raw.githubusercontent.com/winterheart/broadcom-bt-firmware/master/brcm/" + pfx + "-" + vid + "-" + pid + ".hcd";
                        try
                        {
                            byte[] bytes = http.GetByteArrayAsync(url).GetAwaiter().GetResult();
                            if (IsValidBroadcomHcd(bytes))
                            {
                                string dstName = "bt_" + vid + "_" + pid + ".hcd";
                                targetMap[dstName] = bytes;
                                RefreshQueueList();
                                SetStatus(L("Downloaded Broadcom firmware: ", "Firmware Broadcom descargado: ") + pfx + "-" + vid + "-" + pid + ".hcd -> " + dstName, Green);
                                return;
                            }
                        }
                        catch { }
                    }
                }

                // 2. Realtek linux-firmware
                string chip = (selectedChip != "Auto") ? selectedChip : null;
                if (chip == null)
                {
                    var dsDirs = FindDriverStoreDirs(vid, pid, sel != null ? sel.InfPath : "");
                    chip = DetectRealtekChipHint(vid, pid, dsDirs);
                    if (chip == null && (vid == "0bda" || vid == "2550" || vid == "2357" || vid == "37ad" || vid == "0b05" ||
                        prov.IndexOf("Realtek", StringComparison.OrdinalIgnoreCase) >= 0 ||
                        prov.IndexOf("TP-Link", StringComparison.OrdinalIgnoreCase) >= 0))
                    {
                        chip = "rtl8761bu";
                    }
                }

                if (chip != null)
                {
                    string baseUrl = "https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/plain/rtl_bt/";
                    try
                    {
                        byte[] fwBytes = http.GetByteArrayAsync(baseUrl + chip + "_fw.bin").GetAwaiter().GetResult();
                        bool isV2;
                        if (!IsValidRealtekEpatch(fwBytes, out isV2))
                        {
                            SetStatus(L("Downloaded file is RTBTCore v2 or invalid for Xbox 360: ", "El archivo descargado es RTBTCore v2 o no valido en 360: ") + chip, Amber);
                            return;
                        }
                        string dstFw = "bt_" + vid + "_" + pid + "_fw.bin";
                        targetMap[dstFw] = fwBytes;
                        try
                        {
                            byte[] cfgBytes = http.GetByteArrayAsync(baseUrl + chip + "_config.bin").GetAwaiter().GetResult();
                            if (cfgBytes != null && cfgBytes.Length > 0 && cfgBytes.Length <= 256)
                                targetMap["bt_" + vid + "_" + pid + "_config.bin"] = cfgBytes;
                        }
                        catch { }

                        RefreshQueueList();
                        SetStatus(L("Downloaded Realtek firmware: ", "Firmware Realtek descargado: ") + chip + "_fw.bin -> " + dstFw, Green);
                        return;
                    }
                    catch (Exception ex)
                    {
                        SetStatus(L("Could not download " + chip + "_fw.bin: " + ex.Message, "No se pudo descargar " + chip + "_fw.bin: " + ex.Message), Amber);
                        return;
                    }
                }
            }

            SetStatus(L("Could not auto-match this VID:PID online. Pick a Realtek chip manually or use option 3.", "No se pudo identificar el VID:PID en linea. Elige el chip Realtek a mano o usa la opcion 3."), Amber);
        }

        private void DoBrowseLocalFile()
        {
            string vid, pid;
            if (!TryReadVidPid(out vid, out pid)) return;

            using (var ofd = new OpenFileDialog())
            {
                ofd.Filter = "Bluetooth Firmware (*.hcd;*.bin;*.dat)|*.hcd;*.bin;*.dat|All files (*.*)|*.*";
                if (ofd.ShowDialog(this) != DialogResult.OK) return;

                byte[] bytes = File.ReadAllBytes(ofd.FileName);
                string ext = Path.GetExtension(ofd.FileName).ToLowerInvariant();
                if (ext == ".hcd")
                {
                    if (!IsValidBroadcomHcd(bytes))
                    {
                        SetStatus(L("Warning: file does not look like a valid Broadcom .hcd firmware.", "Aviso: el archivo no parece un .hcd Broadcom valido."), Amber);
                        return;
                    }
                    string dst = "bt_" + vid + "_" + pid + ".hcd";
                    targetMap[dst] = bytes;
                    RefreshQueueList();
                    SetStatus(L("Loaded Broadcom file: ", "Archivo Broadcom cargado: ") + dst, Green);
                }
                else
                {
                    if (Path.GetFileName(ofd.FileName).IndexOf("config", StringComparison.OrdinalIgnoreCase) >= 0 && bytes.Length <= 256)
                    {
                        string dstCfg = "bt_" + vid + "_" + pid + "_config.bin";
                        targetMap[dstCfg] = bytes;
                        RefreshQueueList();
                        SetStatus(L("Loaded Realtek config file: ", "Archivo config Realtek cargado: ") + dstCfg, Green);
                        return;
                    }
                    bool isV2;
                    if (!IsValidRealtekEpatch(bytes, out isV2))
                    {
                        SetStatus(isV2
                            ? L("RTBTCore v2 format is not supported on Xbox 360.", "El formato RTBTCore v2 no esta soportado en Xbox 360.")
                            : L("Warning: file does not have a valid Realtek EPATCH header.", "Aviso: el archivo no tiene cabecera Realtek EPATCH valida."), Amber);
                        return;
                    }
                    string dstFw = "bt_" + vid + "_" + pid + "_fw.bin";
                    targetMap[dstFw] = bytes;
                    RefreshQueueList();
                    SetStatus(L("Loaded Realtek firmware file: ", "Firmware Realtek cargado: ") + dstFw, Green);
                }
            }
        }
    }
}
