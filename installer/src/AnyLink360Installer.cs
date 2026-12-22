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
        private Button btnUninstallMode;
        private bool isUninstallMode = false;
        private Label lblTitle, lblSub;
        private int currentPage = 0;

        // Paso 1: tipo de hack
        private RadioButton rbRgh, rbXeu, rbPP;
        private CheckBox chkXboxWirelessFw;
        private Label lblP1FwHint;
        // Origen de los archivos: ultima release de GitHub o archivos locales integrados
        private RadioButton rbSrcGitHub, rbSrcLocal;
        private Label lblSource, lblSourceHint;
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
        private string launchSourceFtpPath = "";
        private string launchFtpPath = "/Hdd1/launch.ini";
        private string ftpRootPath = "/Hdd1";
        private bool isUpdatingExisting = false;
        private string activePluginRel = "AnyLink360.xex";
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
            new[] { "AnyLink 360 v5.1 - Installer", "Back", "Next >", "Install", "Exit",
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
                "",
                "",
                "",
                "",
                "launch.ini saved to {0}.",
                "WARNING: could not write {0} over FTP; saved to /Hdd1/launch.ini instead. On ABadAvatar, save launch.ini to Usb0: in DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANT for ABadAvatar + XeUnshackle:\n\nAnyLink360.xex and the Manager were installed to the internal hard drive (Hdd1:), which is correct.\n\nHowever, ABadAvatar reads launch.ini from your EXPLOIT USB DRIVE (Usb0:), NOT from Hdd1:.\n\nPlease make sure launch.ini (with plugin1 = Hdd:\\AnyLink360.xex) is saved on Usb0:\\launch.ini (in DashLaunch: press RB, select Usb0:, and press X to save) before rebooting.",
                "", "", "",
                "WARNING: existing launch.ini could not be downloaded cleanly over FTP; skipped overwriting it so Aurora boot stays safe.",
                "No launch.ini existed on disk; detected Aurora at {0} and preserved Default = {0}.",
                "Install files source (online / local):",
                "Latest version from GitHub (recommended)",
                "Local files included in this installer (offline)",
                "GitHub downloads the newest plugin and Manager and verifies SHA256. If there is no connection, the local files are used. Local uses the files included in this installer without internet." },
            // ES
            new[] { "AnyLink 360 v5.1 - Instalador", "Atras", "Siguiente >", "Instalar", "Salir",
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
                "",
                "",
                "",
                "",
                "launch.ini guardado en {0}.",
                "AVISO: no se pudo escribir {0} por FTP; se guardo en /Hdd1/launch.ini. En ABadAvatar, guarda launch.ini en Usb0: dentro de DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANTE para ABadAvatar + XeUnshackle:\n\nAnyLink360.xex y el Manager se instalaron en el disco duro interno (Hdd1:), lo cual es correcto.\n\nSin embargo, ABadAvatar lee launch.ini desde tu MEMORIA USB DEL EXPLOIT (Usb0:), NO desde Hdd1:.\n\nAsegurate de guardar launch.ini (con plugin1 = Hdd:\\AnyLink360.xex) en Usb0:\\launch.ini (en DashLaunch: pulsa RB, elige Usb0: y pulsa X para guardar) antes de reiniciar.",
                "", "", "",
                "AVISO: no se pudo leer el launch.ini existente por FTP; se omitio sobrescribirlo para proteger tu arranque en Aurora.",
                "No existia launch.ini; se detecto Aurora en {0} y se guardo Default = {0}.",
                "Origen de los archivos (online / local):",
                "Ultima version de GitHub (recomendado)",
                "Archivos locales incluidos en el instalador (sin conexion)",
                "GitHub descarga el plugin y el Manager mas recientes y verifica su SHA256. Si no hay conexion, se usan los archivos locales. Local usa los archivos incluidos en este instalador sin internet." },
            // PT
            new[] { "AnyLink 360 v5.1 - Instalador", "Voltar", "Avancar >", "Instalar", "Sair",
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
                "",
                "",
                "",
                "",
                "launch.ini salvo em {0}.",
                "AVISO: nao foi possivel gravar {0} via FTP; salvo em /Hdd1/launch.ini. No ABadAvatar, salve launch.ini em Usb0: no DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANTE para ABadAvatar + XeUnshackle:\n\nAnyLink360.xex e o Manager foram instalados no HD interno (Hdd1:), o que esta correto.\n\nPorem, o ABadAvatar le launch.ini do seu PEN DRIVE USB DO EXPLOIT (Usb0:), NAO do Hdd1:.\n\nCertifique-se de que launch.ini (com plugin1 = Hdd:\\AnyLink360.xex) esteja salvo em Usb0:\\launch.ini (no DashLaunch: pressione RB, selecione Usb0: e pressione X para salvar) antes de reiniciar.",
                "", "", "",
                "AVISO: nao foi possivel baixar launch.ini via FTP; a gravacao foi ignorada para proteger o boot no Aurora.",
                "Nenhum launch.ini encontrado; Aurora detetado em {0} e mantido em Default = {0}.",
                "Origem dos arquivos (online / local):",
                "Ultima versao do GitHub (recomendado)",
                "Arquivos locais incluidos no instalador (sem conexao)",
                "GitHub baixa o plugin e o Manager mais recentes e verifica o SHA256. Sem conexao, sao usados os arquivos locais. Local usa os arquivos incluidos neste instalador sem internet." },
            // FR
            new[] { "AnyLink 360 v5.1 - Installateur", "Retour", "Suivant >", "Installer", "Quitter",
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
                "",
                "",
                "",
                "",
                "launch.ini enregistre dans {0}.",
                "AVERTISSEMENT : impossible d'ecrire {0} par FTP ; enregistre dans /Hdd1/launch.ini. Sur ABadAvatar, enregistrez launch.ini sur Usb0: dans DashLaunch (RB -> Usb0 -> X).",
                "IMPORTANT pour ABadAvatar + XeUnshackle :\n\nAnyLink360.xex et le Manager ont ete installes sur le disque dur interne (Hdd1:), ce qui est correct.\n\nCependant, ABadAvatar lit launch.ini depuis votre CLE USB DE L'EXPLOIT (Usb0:), PAS depuis Hdd1:.\n\nAssurez-vous que launch.ini (avec plugin1 = Hdd:\\AnyLink360.xex) soit enregistre sur Usb0:\\launch.ini (dans DashLaunch : appuyez sur RB, selectionnez Usb0: et appuyez sur X pour enregistrer) avant de redemarrer.",
                "", "", "",
                "AVERTISSEMENT : impossible de lire launch.ini via FTP ; ecriture annulee pour preserver votre demarrage Aurora.",
                "Aucun launch.ini trouve ; Aurora detecte sur {0} et configure dans Default = {0}.",
                "Source des fichiers (en ligne / locale) :",
                "Derniere version de GitHub (recommandee)",
                "Fichiers locaux inclus dans l'installateur (hors ligne)",
                "GitHub telecharge le plugin et le Manager les plus recents et verifie le SHA256. Sans connexion, les fichiers locaux sont utilises. Local utilise les fichiers inclus dans cet installateur sans internet." },
            // RU
            new[] { "AnyLink 360 v5.1 - Ustanovshchik", "Nazad", "Daleye >", "Ustanovit", "Vykhod",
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
                "",
                "",
                "",
                "",
                "launch.ini sokhranen v {0}.",
                "PREDUZPREZHDENIE: ne udalos zapisat {0} po FTP; sokhraneno v /Hdd1/launch.ini. Na ABadAvatar sokhranite launch.ini na Usb0: v DashLaunch (RB -> Usb0 -> X).",
                "VAZHNO dlya ABadAvatar + XeUnshackle:\n\nAnyLink360.xex i Manager ustanovleny na vnutrenniy HDD (Hdd1:) — eto pravilno.\n\nOdnako ABadAvatar chitayet launch.ini s USB-fleshki eksployta (Usb0:), a NE s Hdd1:.\n\nUbedites, chto launch.ini (s plugin1 = Hdd:\\AnyLink360.xex) sokhranen na Usb0:\\launch.ini (v DashLaunch: nazhmite RB, vyberite Usb0: i nazhmite X) pered perezagruzkoy.",
                "", "", "",
                "VNIMANIE: ne udalos skachat launch.ini po FTP; perezapis otmenena dlya sokhraneniya zapuska Aurora.",
                "launch.ini otsutstvoval; nayden Aurora ({0}) i dobavlen v Default = {0}.",
                "Istochnik faylov (online / lokalno):",
                "Poslednyaya versiya s GitHub (rekomenduetsya)",
                "Lokalnye fayly vnutri ustanovshchika (bez seti)",
                "GitHub skachivayet noveyshiy plagin i Manager i proveryayet SHA256. Bez soedineniya ispolzuyutsya lokalnye fayly. Local ustanavlivayet fayly iz etogo ustanovshchika bez interneta." },
            // PL
            new[] { "AnyLink 360 v5.1 - Instalator", "Wstecz", "Dalej >", "Zainstaluj", "Wyjdź",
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
                "",
                "",
                "",
                "",
                "launch.ini zapisany w {0}.",
                "OSTRZEZENIE: nie udalo sie zapisac {0} przez FTP; zapisano w /Hdd1/launch.ini. Na ABadAvatar zapisz launch.ini na Usb0: w DashLaunch (RB -> Usb0 -> X).",
                "WAZNE dla ABadAvatar + XeUnshackle:\n\nAnyLink360.xex oraz Manager zostaly zainstalowane na wewnetrznym HDD (Hdd1:), co jest poprawne.\n\nJednak ABadAvatar wczytuje launch.ini z PENDRIVE'A EXPLOITU (Usb0:), a NIE z Hdd1:.\n\nUpewnij sie, ze launch.ini (z plugin1 = Hdd:\\AnyLink360.xex) jest zapisany w Usb0:\\launch.ini (w DashLaunch: nacisnij RB, wybierz Usb0: i nacisnij X) przed ponownym uruchomieniem.",
                "", "", "",
                "OSTRZEZENIE: nie udalo sie pobrac launch.ini przez FTP; pominieto nadpisanie aby chronic start Aurora.",
                "Brak launch.ini na dysku; wykryto Aurora ({0}) i ustawiono Default = {0}.",
                "Zrodlo plikow (online / lokalne):",
                "Najnowsza wersja z GitHub (zalecane)",
                "Pliki lokalne dolaczone do instalatora (offline)",
                "GitHub pobiera najnowszy plugin i Manager oraz sprawdza SHA256. Bez polaczenia uzywane sa pliki lokalne. Local uzywa plikow dolaczonych do tego instalatora bez internetu." },
            // DE
            new[] { "AnyLink 360 v5.1 - Installationsprogramm", "Zurück", "Weiter >", "Installieren", "Beenden",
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
                "",
                "",
                "",
                "",
                "launch.ini gespeichert in {0}.",
                "WARNUNG: {0} konnte nicht per FTP geschrieben werden; stattdessen in /Hdd1/launch.ini gespeichert. Speichern Sie launch.ini bei ABadAvatar in DashLaunch auf Usb0: (RB -> Usb0 -> X).",
                "WICHTIG fuer ABadAvatar + XeUnshackle:\n\nAnyLink360.xex und der Manager wurden auf der internen Festplatte (Hdd1:) installiert — das ist richtig.\n\nABadAvatar liest launch.ini jedoch von Ihrem EXPLOIT-USB-STICK (Usb0:), NICHT von Hdd1:.\n\nBitte stellen Sie vor dem Neustart sicher, dass launch.ini (mit plugin1 = Hdd:\\AnyLink360.xex) auf Usb0:\\launch.ini gespeichert ist (in DashLaunch: RB druecken, Usb0: waehlen und X zum Speichern druecken).",
                "", "", "",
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

        // Textos del modo Desinstalador Completo (7 idiomas).
        private static readonly string[][] kUnTr = new string[7][] {
            // EN
            new[] {
                "Uninstall AnyLink 360 (remove plugin, Manager, configs & all traces)",
                "AnyLink 360 v5.1 - Complete Uninstaller",
                "Removes AnyLink plugin, Manager, configs, firmwares, logs, and launch.ini / pploader.ini entries.",
                "Uninstall",
                "Uninstall progress:",
                "This will permanently remove ALL traces of AnyLink 360 from the selected target:\n\n" +
                " - AnyLink360.xex plugin files and backups\n" +
                " - Apps\\AnyLink 360\\ (configs, remaps, firmwares, logs)\n" +
                " - Apps\\AnyLink 360 Manager\\ and Aurora covers (FFFF3601)\n" +
                " - AnyLink360 lines inside launch.ini and pploader.ini (.bak backup saved)\n\n" +
                "Your dashboard (Default =) and all other plugins will NOT be touched.\n\n" +
                "Do you want to completely uninstall AnyLink 360?",
                "Confirm Complete Uninstall",
                "Starting complete uninstall of AnyLink 360...",
                "Removed AnyLink360 entry ({0} line(s)) from {1} (backup saved).",
                "Removed file: {0}",
                "Removed folder: {0}",
                "Complete uninstall finished ({0} item(s) removed). Reboot your Xbox 360.",
                "No AnyLink 360 files or entries were found on the selected target."
            },
            // ES
            new[] {
                "Desinstalar AnyLink 360 (eliminar plugin, Manager, configs y todo rastro)",
                "AnyLink 360 v5.1 - Desinstalador Completo",
                "Elimina el plugin, Manager, configuraciones, firmwares, logs y entradas de launch.ini / pploader.ini.",
                "Desinstalar",
                "Progreso de desinstalacion:",
                "Esto eliminara permanentemente TODO rastro de AnyLink 360 en el destino seleccionado:\n\n" +
                " - Archivos AnyLink360.xex y respaldos del plugin\n" +
                " - Apps\\AnyLink 360\\ (configuraciones, remapeos, firmwares, logs)\n" +
                " - Apps\\AnyLink 360 Manager\\ y portadas de Aurora (FFFF3601)\n" +
                " - Entradas de AnyLink360 en launch.ini y pploader.ini (se guarda respaldo .bak)\n\n" +
                "Tu dashboard (Default =) y los demas plugins NO se tocaran.\n\n" +
                "Quieres desinstalar por completo AnyLink 360?",
                "Confirmar Desinstalacion Completa",
                "Iniciando desinstalacion completa de AnyLink 360...",
                "Entrada AnyLink360 quitada ({0} linea(s)) de {1} (respaldo guardado).",
                "Archivo eliminado: {0}",
                "Carpeta eliminada: {0}",
                "Desinstalacion completa terminada ({0} elemento(s) eliminados). Reinicia tu Xbox 360.",
                "No se encontraron archivos ni entradas de AnyLink 360 en el destino seleccionado."
            },
            // PT
            new[] {
                "Desinstalar AnyLink 360 (remover plugin, Manager, configs e todos os vestigios)",
                "AnyLink 360 v5.1 - Desinstalador Completo",
                "Remove o plugin, Manager, configuracoes, firmwares, logs e entradas do launch.ini / pploader.ini.",
                "Desinstalar",
                "Progresso da desinstalacao:",
                "Isto removera permanentemente TODOS os vestigios do AnyLink 360 no destino selecionado:\n\n" +
                " - Arquivos AnyLink360.xex e backups do plugin\n" +
                " - Apps\\AnyLink 360\\ (configuracoes, remapeamentos, firmwares, logs)\n" +
                " - Apps\\AnyLink 360 Manager\\ e capas do Aurora (FFFF3601)\n" +
                " - Entradas do AnyLink360 em launch.ini e pploader.ini (backup .bak salvo)\n\n" +
                "Seu dashboard (Default =) e outros plugins NAO serao alterados.\n\n" +
                "Deseja desinstalar completamente o AnyLink 360?",
                "Confirmar Desinstalacao Completa",
                "Iniciando desinstalacao completa do AnyLink 360...",
                "Entrada AnyLink360 removida ({0} linha(s)) de {1} (backup salvo).",
                "Arquivo removido: {0}",
                "Pasta removida: {0}",
                "Desinstalacao completa concluida ({0} item(ns) removidos). Reinicie o Xbox 360.",
                "Nenhum arquivo ou entrada do AnyLink 360 foi encontrado no destino selecionado."
            },
            // FR
            new[] {
                "Desinstaller AnyLink 360 (supprimer plugin, Manager, configs et toutes traces)",
                "AnyLink 360 v5.1 - Desinstallateur Complet",
                "Supprime le plugin, Manager, configurations, firmwares, logs et entrees launch.ini / pploader.ini.",
                "Desinstaller",
                "Progression de la desinstallation :",
                "Ceci supprimera definitivement TOUTES les traces de AnyLink 360 sur la cible :\n\n" +
                " - Fichiers AnyLink360.xex et sauvegardes du plugin\n" +
                " - Apps\\AnyLink 360\\ (configs, remaps, firmwares, logs)\n" +
                " - Apps\\AnyLink 360 Manager\\ et jaquettes Aurora (FFFF3601)\n" +
                " - Entrees AnyLink360 dans launch.ini et pploader.ini (sauvegarde .bak creee)\n\n" +
                "Votre dashboard (Default =) et vos autres plugins NE seront PAS modifies.\n\n" +
                "Voulez-vous desinstaller completement AnyLink 360 ?",
                "Confirmer la Desinstallation Complete",
                "Demarrage de la desinstallation complete de AnyLink 360...",
                "Entree AnyLink360 retiree ({0} ligne(s)) de {1} (sauvegarde creee).",
                "Fichier supprime : {0}",
                "Dossier supprime : {0}",
                "Desinstallation complete terminee ({0} element(s) supprimes). Redemarrez votre Xbox 360.",
                "Aucun fichier ni entree AnyLink 360 trouve sur la cible selectionnee."
            },
            // RU
            new[] {
                "Udalit AnyLink 360 (plagin, Manager, nastroyki i vse sledy)",
                "AnyLink 360 v5.1 - Polnoye Udaleniye",
                "Udalyaet plagin, Manager, nastroyki, proshivki, logi i zapisi v launch.ini / pploader.ini.",
                "Udalit",
                "Progress udaleniya:",
                "Eto navsegda udalit VSE sledy AnyLink 360 s vybrannogo diska:\n\n" +
                " - Fayly plagina AnyLink360.xex i rezervnye kopii\n" +
                " - Apps\\AnyLink 360\\ (nastroyki, proshivki, logi)\n" +
                " - Apps\\AnyLink 360 Manager\\ i oblozhki Aurora (FFFF3601)\n" +
                " - Stroki AnyLink360 v launch.ini i pploader.ini (sohranyayetsya .bak)\n\n" +
                "Vash dashboard (Default =) i drugie plaginy NE budut zatronuty.\n\n" +
                "Polnostyu udalit AnyLink 360?",
                "Podtverzhdeniye Udaleniya",
                "Zapusk polnogo udaleniya AnyLink 360...",
                "Zapis AnyLink360 udalena ({0} strok) iz {1} (kopiya sohranena).",
                "Udalen fayl: {0}",
                "Udalena papka: {0}",
                "Polnoye udaleniye zaversheno ({0} elementov udaleno). Perezagruzite Xbox 360.",
                "Fayly ili zapisi AnyLink 360 ne naydeny."
            },
            // PL
            new[] {
                "Odinstaluj AnyLink 360 (usun plugin, Manager, konfiguracje i wszystkie slady)",
                "AnyLink 360 v5.1 - Pelny Deinstalator",
                "Usuwa plugin, Manager, konfiguracje, firmware, logi oraz wpisy launch.ini / pploader.ini.",
                "Odinstaluj",
                "Postep deinstalacji:",
                "To trwale usunie WSZYSTKIE slady AnyLink 360 z wybranego celu:\n\n" +
                " - Pliki AnyLink360.xex i kopie zapasowe pluginu\n" +
                " - Apps\\AnyLink 360\\ (konfiguracje, firmware, logi)\n" +
                " - Apps\\AnyLink 360 Manager\\ i okladki Aurora (FFFF3601)\n" +
                " - Wpisy AnyLink360 w launch.ini i pploader.ini (zapisana kopia .bak)\n\n" +
                "Twoj dashboard (Default =) i inne pluginy NIE zostana naruszone.\n\n" +
                "Czy chcesz calkowicie odinstalowac AnyLink 360?",
                "Potwierdz Pelna Deinstalacje",
                "Rozpoczynanie pelnej deinstalacji AnyLink 360...",
                "Usunieto wpis AnyLink360 ({0} linii) z {1} (zapisano kopie .bak).",
                "Usunieto plik: {0}",
                "Usunieto folder: {0}",
                "Pelna deinstalacja zakonczona ({0} elementow usunieto). Uruchom ponownie Xbox 360.",
                "Nie znaleziono zadnych plikow ani wpisow AnyLink 360."
            },
            // DE
            new[] {
                "AnyLink 360 deinstallieren (Plugin, Manager, Konfigs & alle Spuren entfernen)",
                "AnyLink 360 v5.1 - Vollstaendige Deinstallation",
                "Entfernt Plugin, Manager, Einstellungen, Firmware, Logs sowie launch.ini / pploader.ini Eintraege.",
                "Deinstallieren",
                "Deinstallationsfortschritt:",
                "Dadurch werden ALLE Spuren von AnyLink 360 dauerhaft entfernt:\n\n" +
                " - AnyLink360.xex Plugin-Dateien und Backups\n" +
                " - Apps\\AnyLink 360\\ (Konfigs, Firmware, Logs)\n" +
                " - Apps\\AnyLink 360 Manager\\ und Aurora-Cover (FFFF3601)\n" +
                " - AnyLink360-Eintraege in launch.ini und pploader.ini (.bak Backup gespeichert)\n\n" +
                "Dein Dashboard (Default =) und andere Plugins bleiben UNVERAENDERT.\n\n" +
                "Moechtest du AnyLink 360 vollstaendig deinstallieren?",
                "Vollstaendige Deinstallation bestaetigen",
                "Starte vollstaendige Deinstallation von AnyLink 360...",
                "AnyLink360-Eintrag ({0} Zeile(n)) aus {1} entfernt (Backup gespeichert).",
                "Datei entfernt: {0}",
                "Ordner entfernt: {0}",
                "Deinstallation abgeschlossen ({0} Element(e) entfernt). Starte die Xbox 360 neu.",
                "Keine AnyLink 360 Dateien oder Eintraege auf dem gewaehlten Ziel gefunden."
            }
        };

        private string U(int key) { return kUnTr[currentLang][key]; }
        private string Uf(int key, params object[] args) { return string.Format(U(key), args); }

        public InstallerForm()
        {
            Text = "AnyLink 360 v5.1 - Installer";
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
            btnBack.Click += (s, e) =>
            {
                if (isUninstallMode && currentPage == 1)
                {
                    isUninstallMode = false;
                    ShowPage(0);
                }
                else if (isUninstallMode && currentPage == 3)
                {
                    ShowPage(1);
                }
                else
                {
                    ShowPage(currentPage - 1);
                }
            };
            btnNext = MakeButton(T(2), new Point(534, 572), 110, Green, Color.Black);
            btnNext.Click += (s, e) => OnNext();
            btnCancel = MakeButton(T(4), new Point(144, 572), 110, Color.FromArgb(60, 26, 26), Color.White);
            btnCancel.Click += (s, e) => Close();

            Controls.AddRange(new Control[] { lblTitle, lblSub, cmbLang, pnlContent, btnBack, btnNext, btnCancel });
        }

        private string ConflictInfoText()
        {
            if (currentLang == 0)
                return "Green = empty | Red = conflict. Known conflicts (UsbdSecPatch.xex, hiddriver.xex, BT360.xex, AmpJack xw/xa) are removed from launch.ini when checked. Stealth, xbdm and other plugins keep their slots.";
            if (currentLang == 1)
                return "Verde = libre | Rojo = conflicto. Los conflictos conocidos (UsbdSecPatch.xex, hiddriver.xex, BT360.xex, AmpJack xw/xa) se quitan de launch.ini si esta marcado. Stealth, xbdm y los demas plugins conservan su slot.";
            return T(18);
        }

        private void ApplyLanguage()
        {
            Text = isUninstallMode ? U(1) : T(0);
            lblTitle.Text = isUninstallMode ? U(1) : T(0);
            lblTitle.ForeColor = isUninstallMode ? Red : Green;
            lblSub.Text = isUninstallMode ? U(2) : "";
            btnBack.Text = T(1);
            if (isUninstallMode)
            {
                btnNext.Text = (currentPage == 1) ? U(3) : T(4);
                btnNext.BackColor = (currentPage == 1) ? Red : Green;
                btnNext.ForeColor = (currentPage == 1) ? Color.White : Color.Black;
            }
            else
            {
                btnNext.Text = currentPage == pages.Length - 1 ? T(3) : T(2);
                btnNext.BackColor = Green;
                btnNext.ForeColor = Color.Black;
            }
            btnCancel.Text = T(4);
            if (btnUninstallMode != null) btnUninstallMode.Text = U(0);

            // Actualizar textos sin reconstruir (conserva el estado del usuario).
            if (lblP1Title != null) lblP1Title.Text = T(5);
            if (chkXboxWirelessFw != null) chkXboxWirelessFw.Text = T(46);
            if (lblP1FwHint != null) lblP1FwHint.Text = T(47);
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
            if (lblConflictInfo != null) lblConflictInfo.Text = ConflictInfoText();

            if (lblP4Title != null) lblP4Title.Text = isUninstallMode ? U(4) : T(19);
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
            if (idx == 0) isUninstallMode = false;
            pnlContent.Controls.Clear();
            Panel p = pages[idx];
            p.Location = Point.Empty;
            pnlContent.Controls.Add(p);
            btnBack.Visible = idx > 0;
            ApplyLanguage();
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
                Location = new Point(12, 176),
                Size = new Size(596, 54),
                AutoSize = false,
                Checked = false,
                ForeColor = Color.White
            };
            lblP1FwHint = new Label
            {
                Text = T(47),
                Location = new Point(36, 232),
                Size = new Size(570, 24),
                ForeColor = Color.LightGray
            };
            var pnlSourceGroup = new Panel { Location = new Point(0, 262), Size = new Size(610, 121) };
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

            btnUninstallMode = new Button
            {
                Text = U(0),
                Location = new Point(16, 398),
                Size = new Size(588, 38),
                BackColor = Color.FromArgb(130, 32, 36),
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat,
                Font = new Font("Segoe UI", 9.5f, FontStyle.Bold),
                Cursor = Cursors.Hand
            };
            btnUninstallMode.FlatAppearance.BorderColor = Red;
            btnUninstallMode.Click += (s, e) =>
            {
                isUninstallMode = true;
                ShowPage(1);
            };

            pages = new Panel[4];
            pages[0] = WrapPage(new Control[] { lblP1Title, pnlVariants, lblP1Hint, chkXboxWirelessFw, lblP1FwHint, pnlSourceGroup, btnUninstallMode });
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
            int firstFixedIndex = -1;
            int firstOtherIndex = -1;
            foreach (var d in DriveInfo.GetDrives())
            {
                if (!d.IsReady) continue;
                if (string.Equals(d.Name, sysRoot, StringComparison.OrdinalIgnoreCase)) continue;
                try { if (Directory.Exists(Path.Combine(d.Name, "Windows", "System32"))) continue; } catch { }
                int idx = cmbDrive.Items.Add(d.Name + "  (" + d.DriveType + ")");
                if (firstOtherIndex < 0) firstOtherIndex = idx;
                if (firstFixedIndex < 0 && d.DriveType == DriveType.Fixed) firstFixedIndex = idx;
            }
            if (firstFixedIndex >= 0) cmbDrive.SelectedIndex = firstFixedIndex;
            else if (firstOtherIndex >= 0) cmbDrive.SelectedIndex = firstOtherIndex;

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

        // Devuelve el alias de unidad Xbox (Hdd:, Usb0:, Usb1:...) del destino
        // real elegido (unidad montada o raiz FTP), sin forzar Hdd1:.
        private string TargetDriveAlias()
        {
            if (useFtp)
            {
                string r = (ftpRootPath ?? "/Hdd1").Trim().TrimEnd('/');
                if (r.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                {
                    string num = r.Substring(4);
                    if (num.Length == 1 && char.IsDigit(num[0])) return "Usb" + num + ":";
                    return "Usb0:";
                }
                if (r.StartsWith("/IntMu", StringComparison.OrdinalIgnoreCase) ||
                    r.StartsWith("/OnBoardMU", StringComparison.OrdinalIgnoreCase)) return "IntMu:";
                return "Hdd:";
            }
            try
            {
                if (!string.IsNullOrEmpty(driveRoot) && driveRoot.Length >= 2)
                {
                    string root = driveRoot.Substring(0, 2) + "\\";
                    var di = new DriveInfo(root);
                    if (ClassifyDrive(di) == "usb") return "Usb0:";
                }
            }
            catch { }
            return "Hdd:";
        }

        private bool HasExistingInstallAtDriveRoot(string root)
        {
            try
            {
                string[] probes = {
                    "AnyLink360.xex", "Plugins\\AnyLink360.xex", "Apps\\AnyLink 360\\AnyLink360.xex",
                    "PeerPressure\\AnyLink360.xex",
                    "Apps\\AnyLink 360 Manager\\default.xex",
                    "Apps\\AnyLink 360\\firmware\\AnyLink360_firmware.pack",
                    "Apps\\AnyLink 360\\config.ini"
                };
                foreach (var p in probes)
                    if (File.Exists(Path.Combine(root, p))) return true;
                string fw = Path.Combine(root, "Apps\\AnyLink 360\\firmware");
                if (Directory.Exists(fw) && Directory.GetFiles(fw).Length > 0) return true;
            }
            catch { }
            return false;
        }

        private bool HasFtpRoot(string rootName)
        {
            string want = "/" + rootName.Trim('/');
            if (ftpDiscoveredRoots.Any(d => string.Equals("/" + d, want, StringComparison.OrdinalIgnoreCase)))
                return true;
            try { return FtpFileExists(want + "/", 2500); } catch { return false; }
        }

        private bool HasExistingInstallAtFtpRoot(string root)
        {
            try
            {
                string[] probes = {
                    "/AnyLink360.xex", "/Plugins/AnyLink360.xex", "/Apps/AnyLink 360/AnyLink360.xex",
                    "/PeerPressure/AnyLink360.xex",
                    "/Apps/AnyLink 360 Manager/default.xex",
                    "/Apps/AnyLink 360/firmware/pack_manifest.txt",
                    "/Apps/AnyLink 360/config.ini"
                };
                foreach (var p in probes)
                    if (FtpFileExists(root + p, 3000)) return true;
            }
            catch { }
            return false;
        }

        private bool ConfirmUsbFreshInstall(string targetLabel, bool isFtp)
        {
            string msg = L(
                "WARNING: no internal Xbox hard drive was detected for this fresh install.\n\n" +
                "The destination selected is " + targetLabel + " (USB).\n" +
                "AnyLink 360 can work from USB, but some consoles, dashboards or exploits may load it poorly from USB. " +
                "For best compatibility use the internal hard drive (Hdd1:) when available.\n\n" +
                "If you continue, the plugin, Manager, all 60 firmware files and launch.ini will be copied to " + targetLabel + ".\n\n" +
                "Do you want to continue installing to " + targetLabel + "?",
                "AVISO: no se detecto un disco duro interno de Xbox para esta instalacion nueva.\n\n" +
                "El destino seleccionado es " + targetLabel + " (USB).\n" +
                "AnyLink 360 puede funcionar desde USB, pero algunas consolas, dashboards o exploits pueden cargarlo mal desde USB. " +
                "Para mejor compatibilidad usa el disco duro interno (Hdd1:) cuando este disponible.\n\n" +
                "Si continuas, el plugin, el Manager, los 60 archivos de firmware y launch.ini se copiaran a " + targetLabel + ".\n\n" +
                "Quieres continuar instalando en " + targetLabel + "?");
            return MessageBox.Show(msg, T(44), MessageBoxButtons.YesNo, MessageBoxIcon.Warning) == DialogResult.Yes;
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
                Text = ConflictInfoText(),
                Location = new Point(8, 285), Size = new Size(600, 52), ForeColor = Color.LightGray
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
                    else if (path.IndexOf("BT360.xex", StringComparison.OrdinalIgnoreCase) >= 0 ||
                             path.IndexOf("Blue360", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "Blue360 / BT360"));
                    }
                    else if (path.IndexOf("XInputCapsPatch", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "XInputCapsPatch"));
                    }
                    else if (path.IndexOf("NetUsb360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                             path.IndexOf("UsbNet360", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "NetUsb360 / UsbNet360"));
                    }
                    else if (path.IndexOf("CUsbEnet", StringComparison.OrdinalIgnoreCase) >= 0 ||
                             path.IndexOf("UsbEnet", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "CUsbEnet"));
                    }
                    else if (path.IndexOf("AmpJack", StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        slotConflict[slotNum] = true;
                        conflicts.Add(Tuple.Create(slotName, "AmpJack"));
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
                isUpdatingExisting = false;
                if (isUninstallMode)
                {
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
                            MessageBox.Show("Cannot operate on your Windows system drive (" + candidateRoot + "). Connect an Xbox drive or select FTP.",
                                T(44), MessageBoxButtons.OK, MessageBoxIcon.Error);
                            return;
                        }
                        driveRoot = candidateRoot;
                    }

                    var confirm = MessageBox.Show(U(5), U(6), MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                    if (confirm != DialogResult.Yes) return;
                    ShowPage(3);
                    RunUninstall();
                    return;
                }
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

                    // Update-in-place: si ya hay una instalacion en alguna unidad,
                    // usar esa misma raiz (no moverla a Hdd1:).
                    string existingRoot = null;
                    foreach (var cand in new[] { "/Hdd1", "/Usb0", "/Usb1", "/Usb2", "/Usb3", "/IntMu" })
                    {
                        if (HasExistingInstallAtFtpRoot(cand)) { existingRoot = cand; break; }
                    }
                    if (existingRoot != null)
                    {
                        ftpRootPath = existingRoot;
                        isUpdatingExisting = true;
                        Log(L("Existing AnyLink 360 installation detected on " + ftpRootPath +
                              ": updating in place (settings and protected files are preserved).",
                              "Instalacion existente de AnyLink 360 detectada en " + ftpRootPath +
                              ": actualizando en el mismo lugar (ajustes y archivos protegidos se conservan)."));
                    }
                    else
                    {
                        ftpRootPath = "/Hdd1";
                        if (!HasFtpRoot("Hdd1"))
                        {
                            if (HasFtpRoot("Usb0")) ftpRootPath = "/Usb0";
                            else if (HasFtpRoot("Usb1")) ftpRootPath = "/Usb1";
                            else if (HasFtpRoot("Usb2")) ftpRootPath = "/Usb2";
                            else if (HasFtpRoot("Usb3")) ftpRootPath = "/Usb3";
                        }
                        if (ftpRootPath.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                        {
                            if (!ConfirmUsbFreshInstall(ftpRootPath, true)) return;
                        }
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
                    isUpdatingExisting = HasExistingInstallAtDriveRoot(candidateRoot);
                    if (isUpdatingExisting)
                    {
                        Log(L("Existing AnyLink 360 installation detected on " + driveName +
                              ": updating in place (settings and protected files are preserved).",
                              "Instalacion existente de AnyLink 360 detectada en " + driveName +
                              ": actualizando en el mismo lugar (ajustes y archivos protegidos se conservan)."));
                    }
                    else if (cls == "usb" || cls == "external")
                    {
                        if (!ConfirmUsbFreshInstall(driveName, false)) return;
                    }
                    driveRoot = candidateRoot;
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
                if (progress.Value >= 100 || isUninstallMode) Close();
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
            launchSourceFtpPath = "";
            bool isBadAvatar = (rbXeu != null && rbXeu.Checked);
            launchFtpPath = isBadAvatar ? "/Usb0/launch.ini" : (ftpRootPath + "/launch.ini");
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
                    ? new[] { "/Usb0", "/Usb1", ftpRootPath, "/Hdd1", "/OnBoardMU", "/IntMu", "/IntMU", "/Hdd" }
                    : new[] { ftpRootPath, "/Hdd1", "/OnBoardMU", "/IntMu", "/IntMU", "/Usb0", "/Usb1", "/Hdd" };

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

                string primaryRoot = isBadAvatar ? "/Usb0" : ftpRootPath;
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
                            launchSourceFtpPath = root + "/launch.ini";
                            if (isBadAvatar)
                            {
                                // ABadAvatar / XeUnshackle boots from USB and reads Usb0:\launch.ini.
                                launchFtpPath = "/Usb0/launch.ini";
                                lastLaunchStatus = "launch.ini: " + root + "/launch.ini -> save Usb0";
                            }
                            else
                            {
                                // Escribir en la unidad destino real, sin forzar Hdd1:.
                                launchFtpPath = ftpRootPath + "/launch.ini";
                                lastLaunchStatus = "launch.ini: " + root + "/launch.ini -> " + launchFtpPath;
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

                // Update-in-place si ya existe una instalacion en el mismo destino:
                // conserva ajustes (config/remap/kbm/dongle) y protege xone_dongle_*;
                // instalacion nueva limpia restos antiguos como antes.
                bool updateMode = isUpdatingExisting || (DetectOldInstallation().Count > 0);
                if (rbPP != null && rbPP.Checked)
                    activePluginRel = "PeerPressure/AnyLink360.xex";
                else
                    activePluginRel = ResolvePluginRelativePath();
                CleanOldInstallation(updateMode);
                CleanupOldFirmware();
                Log(updateMode
                    ? L("Existing installation updated in place (" + activePluginRel + "). User settings preserved.",
                        "Instalacion existente actualizada en el mismo lugar (" + activePluginRel + "). Ajustes de usuario conservados.")
                    : T(23));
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
                    PutFile(xex, activePluginRel);
                }
                else
                {
                    Log(T(27));
                    PutFile(xex, activePluginRel);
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
                    int copied = 0;
                    foreach (var f in Directory.GetFiles(fw))
                    {
                        string fn = Path.GetFileName(f);
                        if (!IsCanonicalFirmwareFileName(fn)) continue;
                        PutFile(f, "Apps/AnyLink 360/firmware/" + fn);
                        copied++;
                    }
                    Log(L(
                        "Canonical firmware installed in " + TargetDriveAlias() + "\\Apps\\AnyLink 360\\firmware (" + copied + " files).",
                        "Firmware canonico instalado en " + TargetDriveAlias() + "\\Apps\\AnyLink 360\\firmware (" + copied + " archivos)."));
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
                     l.IndexOf("Blue360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("XInputCapsPatch", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("NetUsb360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("UsbNet360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("CUsbEnet", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("UsbEnet", StringComparison.OrdinalIgnoreCase) >= 0 ||
                     l.IndexOf("AmpJack", StringComparison.OrdinalIgnoreCase) >= 0 ||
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
                        return TargetDriveAlias() + "\\" + rel.Replace('/', '\\');
                    }
                    var entries = FtpListNames(ftpRootPath + "/" + dirRel + "/");
                    if (entries.Any(n => string.Equals(n, "Aurora.xex", StringComparison.OrdinalIgnoreCase)))
                    {
                        return TargetDriveAlias() + "\\" + rel.Replace('/', '\\');
                    }
                }
                else
                {
                    if (File.Exists(Path.Combine(driveRoot, rel.Replace('/', '\\'))))
                    {
                        return TargetDriveAlias() + "\\" + rel.Replace('/', '\\');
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
                ? "[Plugins]\r\nPlugin1 = " + TargetDriveAlias() + "\\PeerPressure\\xbdm.xex\r\n"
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

            string newLine = "Plugin" + targetSlot + " = " + TargetDriveAlias() + "\\PeerPressure\\AnyLink360.xex";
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
                string targetIni = ftpRootPath.TrimEnd('/') + "/pploader.ini";
                try
                {
                    pploaderFound = FtpFileExists(ftpRootPath.TrimEnd('/') + "/PeerPressure/pploader.xex", 5000) ||
                                    FtpFileExists("/Hdd1/PeerPressure/pploader.xex", 5000);
                }
                catch { }
                if (!pploaderFound)
                {
                    MessageBox.Show(P(2), T(44), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }

                bool usbIni = false, targetIniExists = false;
                xbdmFound = false;
                try
                {
                    usbIni = FtpFileExists("/Usb0/pploader.ini", 4000) &&
                             !string.Equals(targetIni, "/Usb0/pploader.ini", StringComparison.OrdinalIgnoreCase);
                    targetIniExists = FtpFileExists(targetIni, 4000);
                    xbdmFound = FtpFileExists(ftpRootPath.TrimEnd('/') + "/PeerPressure/xbdm.xex", 4000) ||
                                FtpFileExists("/Hdd1/PeerPressure/xbdm.xex", 4000);
                }
                catch { }

                if (usbIni)
                {
                    if (!AddFtpPploaderTarget("/Usb0/pploader.ini", true, "")) return false;
                }
                if (targetIniExists)
                {
                    if (!AddFtpPploaderTarget(targetIni, true, "")) return false;
                }
                else
                {
                    if (!AddFtpPploaderTarget(targetIni, false,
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
            string newLine = "plugin" + target + " = " + TargetDriveAlias() + "\\" +
                             activePluginRel.Replace('/', '\\');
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

        private bool TargetFileExists(string rel)
        {
            if (string.IsNullOrEmpty(rel)) return false;
            string norm = rel.Replace('\\', '/').TrimStart('/');
            if (useFtp)
            {
                try { return FtpFileExists(ftpRootPath.TrimEnd('/') + "/" + norm, 3500); }
                catch { return false; }
            }
            try { return File.Exists(Path.Combine(driveRoot, norm.Replace('/', '\\'))); }
            catch { return false; }
        }

        private string ResolvePluginRelativePath()
        {
            // 1. Misma ruta/ubicacion registrada en launch.ini (update-in-place).
            if (!string.IsNullOrEmpty(launchRaw))
            {
                foreach (var rawLine in launchRaw.Split('\n'))
                {
                    var m = Regex.Match(rawLine.TrimEnd('\r'), @"^\s*plugin\s*[1-5]\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                    if (!m.Success) continue;
                    string val = m.Groups[1].Value;
                    int comment = val.IndexOfAny(new[] { ';', '#' });
                    if (comment >= 0) val = val.Substring(0, comment);
                    val = val.Trim().Trim('"');
                    if (val.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) < 0 &&
                        val.IndexOf("BT360", StringComparison.OrdinalIgnoreCase) < 0) continue;
                    val = val.Replace('/', '\\').Trim();
                    int colon = val.IndexOf(':');
                    if (colon >= 0) val = val.Substring(colon + 1);
                    val = val.TrimStart('\\');
                    if (val.Length == 0 || val.Contains("..")) continue;
                    if (!val.EndsWith(".xex", StringComparison.OrdinalIgnoreCase)) continue;
                    return val.Replace('\\', '/');
                }
            }
            // 2. Archivo existente en el destino.
            foreach (var cand in new[] { "Plugins/AnyLink360.xex", "AnyLink360.xex", "Apps/AnyLink 360/AnyLink360.xex" })
            {
                if (TargetFileExists(cand)) return cand;
            }
            return "AnyLink360.xex";
        }

        private static bool IsCanonicalFirmwareFileName(string name)
        {
            if (string.IsNullOrEmpty(name)) return false;
            if (IsLegacyInstallerFirmwareName(name)) return false;
            string lower = name.ToLowerInvariant();
            if (lower == "pack_manifest.txt" || lower == "dongle.ini") return false;
            return lower.EndsWith(".bin") || lower.EndsWith(".hcd") ||
                   lower.EndsWith(".sfi") || lower.EndsWith(".ddc") ||
                   lower.EndsWith(".bseq");
        }

        private static bool IsLegacyInstallerFirmwareName(string name)
        {
            if (string.IsNullOrEmpty(name)) return false;
            string lower = name.ToLowerInvariant();
            if (lower == "rtl8192ee_fw.bin" || lower == "rtl8192eu_fw.bin") return true;
            if (!lower.StartsWith("bt_")) return false;
            return lower.EndsWith(".hcd") || lower.EndsWith("_fw.bin") || lower.EndsWith("_config.bin");
        }

        private HashSet<string> LoadDongleProtectedFirmwareNames()
        {
            var prot = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            prot.Add("xone_dongle_02fe.bin");
            prot.Add("xone_dongle_02e6.bin");
            var texts = new List<string>();
            string[] rels = { "Apps/AnyLink 360/dongle.ini", "Apps/AnyLink 360/firmware/dongle.ini" };
            foreach (var rel in rels)
            {
                try
                {
                    if (useFtp)
                    {
                        string p = ftpRootPath.TrimEnd('/') + "/" + rel;
                        if (FtpFileExists(p, 3000)) texts.Add(DecodeTextSmart(FtpDownload(p, 6000)));
                    }
                    else
                    {
                        string p = Path.Combine(driveRoot, rel.Replace('/', '\\'));
                        if (File.Exists(p)) texts.Add(DecodeTextSmart(File.ReadAllBytes(p)));
                    }
                }
                catch { }
            }
            foreach (var text in texts)
            {
                foreach (var rawLine in text.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n'))
                {
                    string line = rawLine.Trim();
                    if (line.Length == 0 || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
                    int hash = line.IndexOf('#'), semi = line.IndexOf(';');
                    int cut = -1;
                    if (hash >= 0) cut = hash;
                    if (semi >= 0 && (cut < 0 || semi < cut)) cut = semi;
                    if (cut >= 0) line = line.Substring(0, cut).Trim();
                    int eq = line.IndexOf('=');
                    if (eq <= 0) continue;
                    string key = line.Substring(0, eq).Trim();
                    string val = line.Substring(eq + 1).Trim();
                    if (!key.Equals("firmware", StringComparison.OrdinalIgnoreCase) &&
                        !key.Equals("config", StringComparison.OrdinalIgnoreCase)) continue;
                    if (val.Length >= 2 && ((val[0] == '"' && val[val.Length - 1] == '"') ||
                                            (val[0] == '\'' && val[val.Length - 1] == '\'')))
                        val = val.Substring(1, val.Length - 2);
                    val = val.Replace('/', '\\');
                    int slash = val.LastIndexOf('\\');
                    if (slash >= 0) val = val.Substring(slash + 1);
                    val = val.Trim();
                    if (val.Length > 0) prot.Add(val);
                }
            }
            return prot;
        }

        private void CleanupOldFirmware()
        {
            // Transicion v4.1 -> v5.0: retirar restos de instaladores antiguos
            // (rtl8192ee/eu y extracciones bt_<vid>_<pid>_*), nunca xone_dongle_*
            // ni archivos referenciados por dongle.ini (firmware=/config=).
            var prot = LoadDongleProtectedFirmwareNames();
            int removed = 0;
            string fwRel = "Apps/AnyLink 360/firmware";
            try
            {
                if (useFtp)
                {
                    string dir = ftpRootPath.TrimEnd('/') + "/" + fwRel + "/";
                    foreach (var name in FtpListNames(dir))
                    {
                        if (!IsLegacyInstallerFirmwareName(name) || prot.Contains(name)) continue;
                        FtpDeleteFile(dir + name);
                        removed++;
                    }
                }
                else
                {
                    string dir = Path.Combine(driveRoot, fwRel.Replace('/', '\\'));
                    if (Directory.Exists(dir))
                    {
                        foreach (var f in Directory.GetFiles(dir))
                        {
                            string name = Path.GetFileName(f);
                            if (!IsLegacyInstallerFirmwareName(name) || prot.Contains(name)) continue;
                            try { File.SetAttributes(f, FileAttributes.Normal); File.Delete(f); removed++; } catch { }
                        }
                    }
                }
            }
            catch { }
            if (removed > 0)
                Log(L("Old legacy firmware files removed: " + removed, "Archivos de firmware antiguos eliminados: " + removed));
        }

        // ----------------------------------------------------------------
        // Deteccion y limpieza de instalacion anterior
        // ----------------------------------------------------------------
        private List<string> DetectOldInstallation()
        {
            var found = new List<string>();
            if (useFtp)
            {
                if (HasExistingInstallAtFtpRoot(ftpRootPath))
                    found.Add("existing AnyLink 360 install on " + ftpRootPath);
                if (!string.IsNullOrEmpty(launchRaw) && launchRaw.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0)
                    found.Add("launch.ini (already listed AnyLink360.xex)");
                return found;
            }
            if (File.Exists(Path.Combine(driveRoot, "AnyLink360.xex")))
                found.Add("AnyLink360.xex (previous plugin)");
            if (File.Exists(Path.Combine(driveRoot, "Plugins", "AnyLink360.xex")))
                found.Add("Plugins\\AnyLink360.xex (previous plugin)");
            if (Directory.Exists(Path.Combine(driveRoot, "Apps", "AnyLink 360 Manager")))
                found.Add("Apps\\AnyLink 360 Manager (previous Manager)");
            string cfgDir = Path.Combine(driveRoot, "Apps", "AnyLink 360");
            if (Directory.Exists(cfgDir))
            {
                foreach (var f in new[] { "config.ini", "remap.ini", "kbm.ini", "AnyLink360.log" })
                    if (File.Exists(Path.Combine(cfgDir, f))) found.Add("Apps\\AnyLink 360\\" + f);
            }
            return found;
        }

        private void CleanOldInstallation(bool updateMode)
        {
            // Limpieza de plugins antiguos y restos de BT360. En update-in-place
            // (updateMode=true) se conservan los ajustes del usuario.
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
                if (!updateMode)
                {
                    foreach (var f in cfgFiles) { try { FtpDeleteFile(ftpRootPath + "/Apps/AnyLink 360/" + f); } catch { } }
                    foreach (var m in mgrFiles) { try { FtpDeleteFile(ftpRootPath + "/Apps/AnyLink 360 Manager/" + m); } catch { } }
                }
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
                if (!updateMode)
                {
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
                    try
                    {
                        bool isBadAvatar = (rbXeu != null && rbXeu.Checked);
                        // Solo tocar el .bak de Usb0 cuando es XeUnshackle/ABadAvatar
                        // (o cuando Usb0 es la unidad destino real).
                        if (!string.IsNullOrEmpty(launchSourceFtpPath) &&
                            (isBadAvatar || string.Equals(launchSourceFtpPath, launchFtpPath, StringComparison.OrdinalIgnoreCase)))
                            FtpUpload(launchSourceFtpPath + ".bak", new System.Text.UTF8Encoding(false).GetBytes(launchBackupRaw));
                        if (!string.Equals(launchSourceFtpPath, launchFtpPath, StringComparison.OrdinalIgnoreCase) &&
                            (isBadAvatar || launchFtpPath.IndexOf("/Usb", StringComparison.OrdinalIgnoreCase) == 0))
                            FtpUpload(launchFtpPath + ".bak", new System.Text.UTF8Encoding(false).GetBytes(launchBackupRaw));
                    }
                    catch { }
                }
                try
                {
                    FtpUpload(launchFtpPath, payload);
                    Log(Tf(56, launchFtpPath));
                    if (rbXeu != null && rbXeu.Checked &&
                        launchFtpPath.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                    {
                        // XeUnshackle/ABadAvatar lee Usb0; si el destino principal es otra
                        // unidad (p. ej. Hdd1) escribir tambien launch.ini alli.
                        string targetLaunch = (ftpRootPath.TrimEnd('/') + "/launch.ini");
                        if (!string.Equals(targetLaunch, "/Usb0/launch.ini", StringComparison.OrdinalIgnoreCase))
                        {
                            try
                            {
                                if (FtpFileExists(targetLaunch, 4000))
                                {
                                    try
                                    {
                                        byte[] oldIni = FtpDownload(targetLaunch, 6000);
                                        if (oldIni != null && oldIni.Length > 0)
                                            FtpUpload(targetLaunch + ".bak", oldIni);
                                    }
                                    catch { }
                                }
                                FtpUpload(targetLaunch, payload);
                                Log(Tf(56, targetLaunch));
                            }
                            catch { }
                        }
                    }
                }
                catch when (rbXeu != null && rbXeu.Checked && launchFtpPath.StartsWith("/Usb", StringComparison.OrdinalIgnoreCase))
                {
                    string targetLaunch = (ftpRootPath.TrimEnd('/') + "/launch.ini");
                    FtpUpload(targetLaunch, payload);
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
                        !Regex.IsMatch(prefix, @"^(?:Hdd1?|Usb[0-3]?|IntMu):", RegexOptions.IgnoreCase))
                    {
                        continue;
                    }
                    prefix = Regex.Replace(prefix, @"^(?:Hdd1?|Usb[0-3]?|IntMu):", "", RegexOptions.IgnoreCase).Trim('/');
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

        private bool FtpDeleteFileChecked(string path)
        {
            try
            {
                FtpWithPassiveFallback(passive =>
                {
                    var req = MakeFtp(path, WebRequestMethods.Ftp.DeleteFile, passive, 6000);
                    using (var r = (FtpWebResponse)req.GetResponse()) { }
                    return true;
                });
                return true;
            }
            catch { return false; }
        }

        private bool FtpRemoveDirectoryChecked(string path)
        {
            try
            {
                FtpWithPassiveFallback(passive =>
                {
                    var req = MakeFtp(path, WebRequestMethods.Ftp.RemoveDirectory, passive, 6000);
                    using (var r = (FtpWebResponse)req.GetResponse()) { }
                    return true;
                });
                return true;
            }
            catch { return false; }
        }

        private static bool IsSafeUninstallDirPath(string p)
        {
            if (string.IsNullOrWhiteSpace(p)) return false;
            string n = p.Replace('\\', '/');
            if (n.Contains("..")) return false;
            return n.IndexOf("/Apps/AnyLink 360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                   n.IndexOf("/Apps/BT360", StringComparison.OrdinalIgnoreCase) >= 0 ||
                   n.IndexOf("/FFFF3601_", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        private int FtpDeleteDirectoryRecursive(string ftpDir, int depth)
        {
            if (depth > 5 || !IsSafeUninstallDirPath(ftpDir)) return 0;
            string cleanDir = ftpDir.TrimEnd('/');
            int removed = 0;
            List<string> entries;
            try
            {
                entries = FtpListNamesStrict(cleanDir + "/", 6000);
            }
            catch
            {
                return 0;
            }
            foreach (var name in entries)
            {
                if (string.IsNullOrWhiteSpace(name) || name == "." || name == "..") continue;
                string child = cleanDir + "/" + name;
                if (FtpDeleteFileChecked(child))
                {
                    removed++;
                }
                else
                {
                    removed += FtpDeleteDirectoryRecursive(child, depth + 1);
                }
            }
            if (FtpRemoveDirectoryChecked(cleanDir))
                removed++;
            return removed;
        }

        private static bool DeleteLocalDirectoryForce(string path)
        {
            if (!Directory.Exists(path)) return false;
            try
            {
                foreach (var f in Directory.GetFiles(path, "*", SearchOption.AllDirectories))
                {
                    try { File.SetAttributes(f, FileAttributes.Normal); } catch { }
                }
                Directory.Delete(path, true);
                return true;
            }
            catch
            {
                return false;
            }
        }

        private static string StripAnyLinkFromIniText(string raw, bool isPploader, out int removedLines)
        {
            removedLines = 0;
            if (string.IsNullOrEmpty(raw)) return raw;
            bool useCrlf = raw.Contains("\r\n");
            string nl = useCrlf ? "\r\n" : "\n";
            var lines = raw.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
            var outLines = new List<string>(lines.Length);
            foreach (var line in lines)
            {
                string trimmed = line.Trim();
                if (trimmed.Length > 0 && trimmed[0] != ';' && trimmed[0] != '#')
                {
                    var m = Regex.Match(trimmed, @"^(plugin\s*[1-5])\s*=\s*(.*)$", RegexOptions.IgnoreCase);
                    if (m.Success)
                    {
                        string val = m.Groups[2].Value;
                        int cmt = val.IndexOfAny(new[] { ';', '#' });
                        if (cmt >= 0) val = val.Substring(0, cmt);
                        if (val.IndexOf("AnyLink360", StringComparison.OrdinalIgnoreCase) >= 0)
                        {
                            removedLines++;
                            if (isPploader)
                            {
                                // En pploader.ini se omite la linea del plugin AnyLink.
                                continue;
                            }
                            outLines.Add(m.Groups[1].Value.Trim() + " = ");
                            continue;
                        }
                    }
                }
                outLines.Add(line);
            }
            return string.Join(nl, outLines);
        }

        private void RunUninstall()
        {
            isInstalling = true;
            btnBack.Enabled = false;
            btnNext.Enabled = false;
            btnCancel.Enabled = false;
            progress.Value = 0;
            if (txtLog != null) txtLog.Clear();

            int totalRemoved = 0;
            try
            {
                Log(U(7));
                SetProgress(8);

                var utf8NoBom = new UTF8Encoding(false);
                var ftpRoots = new List<string>();
                if (useFtp)
                {
                    Action<string> addRoot = (r) =>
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
                        if (!ftpRoots.Any(x => string.Equals(x, norm, StringComparison.OrdinalIgnoreCase)))
                            ftpRoots.Add(norm);
                    };
                    foreach (var d in ftpDiscoveredRoots) addRoot(d);
                    foreach (var fb in new[] { "/Hdd1", "/Usb0", "/Usb1", "/Usb2", "/Usb3", "/IntMu", "/OnBoardMU" }) addRoot(fb);
                }

                // 1. Limpiar entradas AnyLink360 de launch.ini y pploader.ini (conservando Default = y otros plugins).
                SetProgress(18);
                if (useFtp)
                {
                    foreach (var root in ftpRoots)
                    {
                        foreach (var iniPair in new[] {
                            Tuple.Create(root + "/launch.ini", false),
                            Tuple.Create(root + "/PeerPressure/pploader.ini", true),
                            Tuple.Create(root + "/pploader.ini", true)
                        })
                        {
                            string iniPath = iniPair.Item1;
                            bool isPp = iniPair.Item2;
                            try
                            {
                                if (!FtpFileExists(iniPath, 2500)) continue;
                                byte[] rawBytes = FtpDownload(iniPath, 6000);
                                string text = DecodeTextSmart(rawBytes);
                                int removed = 0;
                                string cleaned = StripAnyLinkFromIniText(text, isPp, out removed);
                                if (removed > 0)
                                {
                                    try { FtpUpload(iniPath + ".bak", rawBytes); } catch { }
                                    FtpUpload(iniPath, utf8NoBom.GetBytes(cleaned));
                                    totalRemoved += removed;
                                    Log(Uf(8, removed, iniPath));
                                }
                            }
                            catch { }
                        }
                    }
                }
                else
                {
                    foreach (var iniPair in new[] {
                        Tuple.Create(Path.Combine(driveRoot, "launch.ini"), false),
                        Tuple.Create(Path.Combine(driveRoot, "PeerPressure", "pploader.ini"), true),
                        Tuple.Create(Path.Combine(driveRoot, "pploader.ini"), true)
                    })
                    {
                        string iniPath = iniPair.Item1;
                        bool isPp = iniPair.Item2;
                        if (!File.Exists(iniPath)) continue;
                        try
                        {
                            byte[] rawBytes = File.ReadAllBytes(iniPath);
                            string text = DecodeTextSmart(rawBytes);
                            int removed = 0;
                            string cleaned = StripAnyLinkFromIniText(text, isPp, out removed);
                            if (removed > 0)
                            {
                                try { File.WriteAllBytes(iniPath + ".bak", rawBytes); } catch { }
                                File.WriteAllText(iniPath, cleaned, utf8NoBom);
                                totalRemoved += removed;
                                Log(Uf(8, removed, iniPath));
                            }
                        }
                        catch { }
                    }
                }

                // 2. Eliminar todos los binarios, respaldos y logs sueltos de AnyLink.
                SetProgress(42);
                string[] pluginAndRootFiles = {
                    "AnyLink360.xex", "AnyLink360.xex.bak", "AnyLink360.xex.old", "AnyLink360.xex.tmp", "AnyLink360.xex.new",
                    "AnyLink360_RGH.xex", "AnyLink360_RGH_JTAG.xex", "AnyLink360_XeUnshackle.xex", "AnyLink360_PeerPressure.xex",
                    "Plugins/AnyLink360.xex", "Plugins/AnyLink360.xex.bak",
                    "Plugins/AnyLink360_RGH.xex", "Plugins/AnyLink360_RGH_JTAG.xex", "Plugins/AnyLink360_XeUnshackle.xex",
                    "PeerPressure/AnyLink360.xex", "PeerPressure/AnyLink360.xex.bak", "PeerPressure/AnyLink360_PeerPressure.xex",
                    "AnyLink360.log", "AnyLink360.log.old", "manager.log", "manager.log.old", "boot.lock"
                };

                if (useFtp)
                {
                    foreach (var root in ftpRoots)
                    {
                        foreach (var rel in pluginAndRootFiles)
                        {
                            string p = root + "/" + rel;
                            if (FtpDeleteFileChecked(p))
                            {
                                totalRemoved++;
                                Log(Uf(9, p));
                            }
                        }
                    }
                }
                else
                {
                    foreach (var rel in pluginAndRootFiles)
                    {
                        string fp = Path.Combine(driveRoot, rel.Replace('/', '\\'));
                        if (!File.Exists(fp)) continue;
                        try
                        {
                            File.SetAttributes(fp, FileAttributes.Normal);
                            File.Delete(fp);
                            totalRemoved++;
                            Log(Uf(9, fp));
                        }
                        catch { }
                    }
                }

                // 3. Eliminar carpetas completas Apps\AnyLink 360 y Apps\AnyLink 360 Manager (incluye firmware, configs, logs).
                SetProgress(68);
                string[] anylinkFolders = {
                    "Apps/AnyLink 360",
                    "Apps/AnyLink 360 Manager"
                };
                if (useFtp)
                {
                    foreach (var root in ftpRoots)
                    {
                        foreach (var rel in anylinkFolders)
                        {
                            string dir = root + "/" + rel;
                            int n = FtpDeleteDirectoryRecursive(dir, 0);
                            if (n > 0)
                            {
                                totalRemoved += n;
                                Log(Uf(10, dir + " (" + n + ")"));
                            }
                        }
                    }
                }
                else
                {
                    foreach (var rel in anylinkFolders)
                    {
                        string dp = Path.Combine(driveRoot, rel.Replace('/', '\\'));
                        if (DeleteLocalDirectoryForce(dp))
                        {
                            totalRemoved++;
                            Log(Uf(10, dp));
                        }
                    }
                }

                // 4. Limpiar portadas de Aurora (GameData/FFFF3601_*) si existen.
                SetProgress(88);
                string[] auroraRoots = { "AuroraLaunch", "Aurora", "Apps/Aurora", "Dashboard/Aurora", "Aurora 0.7b", "Aurora 0.7b.2" };
                if (useFtp)
                {
                    foreach (var root in ftpRoots)
                    {
                        foreach (var ar in auroraRoots)
                        {
                            string gd = root + "/" + ar + "/Data/GameData";
                            foreach (var entry in FtpListNames(gd + "/", 3500))
                            {
                                if (!entry.StartsWith("FFFF3601_", StringComparison.OrdinalIgnoreCase)) continue;
                                string sub = gd + "/" + entry;
                                int n = FtpDeleteDirectoryRecursive(sub, 0);
                                if (n > 0)
                                {
                                    totalRemoved += n;
                                    Log(Uf(10, sub));
                                }
                            }
                        }
                    }
                }
                else
                {
                    foreach (var ar in auroraRoots)
                    {
                        string gd = Path.Combine(driveRoot, ar.Replace('/', '\\'), "Data", "GameData");
                        if (!Directory.Exists(gd)) continue;
                        try
                        {
                            foreach (var sub in Directory.GetDirectories(gd, "FFFF3601_*"))
                            {
                                if (DeleteLocalDirectoryForce(sub))
                                {
                                    totalRemoved++;
                                    Log(Uf(10, sub));
                                }
                            }
                        }
                        catch { }
                    }
                }

                SetProgress(100);
                if (totalRemoved > 0)
                    Log(Uf(11, totalRemoved));
                else
                    Log(U(12));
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
                btnNext.Text = T(4);
                btnNext.BackColor = Green;
                btnNext.ForeColor = Color.Black;
            }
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
