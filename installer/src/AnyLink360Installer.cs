using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Net;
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
        private Label lblLog;
        // Etiquetas traducibles (para poder actualizar su texto al cambiar idioma)
        private Label lblP1Title, lblP1Hint;
        private Label lblP2Title, lblP2FtpData, lblP2Ip, lblP2User, lblP2Pass;
        private Label lblP3Title, lblP4Title;

        private string baseDir;
        private bool useFtp;
        private string driveRoot = "";
        private string ftpHost = "", ftpUser = "xbox", ftpPass = "xbox";
        private string launchRaw = "";
        private string launchFtpPath = "";
        private string ftpRootPath = "/Hdd1";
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
                "Remove conflicting plugins (UsbdSecPatch/hiddriver) from ALL slots",
                "Green = empty | Red = conflict. Choose \"Auto\" to use the first empty slot, or select a specific slot to install there (its content will be replaced).",
                "Installation progress:", "First empty slot (recommended)", "(empty)", "[CONFLICT]" },
            // ES
            new[] { "AnyLink 360 v3.0 - Instalador", "Atras", "Siguiente >", "Instalar", "Salir",
                "Selecciona el tipo de hack de tu consola:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (o BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "El instalador copiara la variante correcta del plugin segun tu eleccion.",
                "Como esta conectado el disco duro interno de la Xbox 360?",
                "Disco montado en este PC (USB/SATA)", "Por FTP (red)",
                "Datos FTP (solo si eliges FTP):", "IP Xbox:", "Usuario:", "Clave:",
                "Selecciona el slot de DashLaunch para AnyLink 360:",
                "Quitar plugins conflictivos (UsbdSecPatch/hiddriver) de TODOS los slots",
                "Verde = vacio | Rojo = conflicto. Elige \"Auto\" para usar el primer slot vacio, o selecciona un slot concreto para instalarlo ahi (se reemplazara su contenido).",
                "Progreso de la instalacion:", "Primer slot vacio (recomendado)", "(vacio)", "[CONFLICTO]" },
            // PT
            new[] { "AnyLink 360 v3.0 - Instalador", "Voltar", "Avancar >", "Instalar", "Sair",
                "Selecione o tipo de hack da sua consola:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (ou BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "O instalador copiara a variante correta do plugin conforme sua escolha.",
                "Como o disco rigido interno do Xbox 360 esta conectado?",
                "Disco montado neste PC (USB/SATA)", "Por FTP (rede)",
                "Dados FTP (apenas se escolher FTP):", "IP Xbox:", "Usuario:", "Senha:",
                "Selecione o slot do DashLaunch para o AnyLink 360:",
                "Remover plugins conflitantes (UsbdSecPatch/hiddriver) de TODOS os slots",
                "Verde = vazio | Vermelho = conflito. Escolha \"Auto\" para usar o primeiro slot vazio, ou selecione um slot especifico.",
                "Progresso da instalacao:", "Primeiro slot vazio (recomendado)", "(vazio)", "[CONFLITO]" },
            // FR
            new[] { "AnyLink 360 v3.0 - Installateur", "Retour", "Suivant >", "Installer", "Quitter",
                "Selectionnez le type de hack de votre console :", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (ou BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "L'installateur copiera la bonne variante du plugin selon votre choix.",
                "Comment le disque dur interne de la Xbox 360 est-il connecte ?",
                "Disque monte sur ce PC (USB/SATA)", "Par FTP (reseau)",
                "Donnees FTP (uniquement si vous choisissez FTP) :", "IP Xbox :", "Utilisateur :", "Mot de passe :",
                "Selectionnez le slot DashLaunch pour AnyLink 360 :",
                "Supprimer les plugins conflictuels (UsbdSecPatch/hiddriver) de TOUS les slots",
                "Vert = vide | Rouge = conflit. Choisissez \"Auto\" pour utiliser le premier slot vide, ou selectionnez un slot precis.",
                "Progression de l'installation :", "Premier slot vide (recommande)", "(vide)", "[CONFLIT]" },
            // RU
            new[] { "AnyLink 360 v3.0 - Ustanovshchik", "Nazad", "Daleye >", "Ustanovit", "Vykhod",
                "Vyberite tip vzloma vashey konsoli:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (ili BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "Ustanovshchik skopiruyet pravilnyy variant plagina.",
                "Kak podklyuchen vnutrenniy zhestkiy disk Xbox 360?",
                "Disk, smontirovannyy na etom PK (USB/SATA)", "Cherez FTP (set)",
                "Dannye FTP (tolko esli vy vybrali FTP):", "IP Xbox:", "Polzovatel:", "Parol:",
                "Vyberite slot DashLaunch dlya AnyLink 360:",
                "Udalit konfliktnyye plaginy (UsbdSecPatch/hiddriver) iz VSEKH slotov",
                "Zelenyy = pustoy | Krasnyy = konflikt. Vyberite \"Auto\" dlya pervogo pustogo slota.",
                "Progress ustanovki:", "Pervyy pustoy slot (rekomenduyetsya)", "(pustoy)", "[KONFLIKT]" },
            // PL
            new[] { "AnyLink 360 v3.0 - Instalator", "Wstecz", "Dalej >", "Zainstaluj", "Wyjdź",
                "Wybierz typ hacka swojej konsoli:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (lub BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "Instalator skopiuje właściwy wariant pluginu zgodnie z wyborem.",
                "Jak podłączony jest wewnętrzny dysk twardy Xbox 360?",
                "Dysk zamontowany na tym komputerze (USB/SATA)", "Przez FTP (sieć)",
                "Dane FTP (tylko jeśli wybierzesz FTP):", "IP Xbox:", "Użytkownik:", "Hasło:",
                "Wybierz slot DashLaunch dla AnyLink 360:",
                "Usuń konfliktujące pluginy (UsbdSecPatch/hiddriver) ze WSZYSTKICH slotów",
                "Zielony = pusty | Czerwony = konflikt. Wybierz \"Auto\" dla pierwszego pustego slotu.",
                "Postęp instalacji:", "Pierwszy pusty slot (zalecane)", "(pusty)", "[KONFLIKT]" },
            // DE
            new[] { "AnyLink 360 v3.0 - Installationsprogramm", "Zurück", "Weiter >", "Installieren", "Beenden",
                "Wählen Sie den Hack-Typ Ihrer Konsole:", "RGH / JTAG  ->  AnyLink360_RGH.xex",
                "ABadAvatar + XeUnshackle (oder BadUpdate)  ->  AnyLink360_XeUnshackle.xex",
                "Das Installationsprogramm kopiert die richtige Plugin-Variante.",
                "Wie ist die interne Festplatte der Xbox 360 angeschlossen?",
                "Laufwerk an diesem PC gemountet (USB/SATA)", "Über FTP (Netzwerk)",
                "FTP-Daten (nur bei FTP):", "Xbox-IP:", "Benutzer:", "Passwort:",
                "Wählen Sie den DashLaunch-Slot für AnyLink 360:",
                "Konflikt-Plugins (UsbdSecPatch/hiddriver) aus ALLEN Slots entfernen",
                "Grün = leer | Rot = Konflikt. Wählen Sie \"Auto\" für den ersten leeren Slot.",
                "Installationsfortschritt:", "Erster leerer Slot (empfohlen)", "(leer)", "[KONFLIKT]" }
        };

        private string T(int key) { return kTr[currentLang][key]; }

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
            baseDir = Path.GetDirectoryName(Environment.ProcessPath) ?? AppDomain.CurrentDomain.BaseDirectory;

            BuildShell();
            BuildWelcomePage();
            BuildDestPage();
            BuildConflictPage();
            BuildInstallPage();
            ShowPage(0);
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
                if (lvConflicts.Items.Count > prev + 1 && prev >= -1)
                    lvConflicts.Items[prev + 1].Selected = true;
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
            pages = new Panel[4];
            pages[0] = WrapPage(new Control[] { lblP1Title, rbRgh, rbXeu, lblP1Hint });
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
                lblDriveInfo.Text = "ATENCION: " + driveName + " es una memoria USB (Removable).\nAnyLink 360 NO funciona en USB: puede crashear la consola.\nNecesitas el HDD interno (Hdd1:).";
            }
            else if (cls == "external")
            {
                lblDriveInfo.ForeColor = Amber;
                lblDriveInfo.Text = "AVISO: " + driveName + " parece un disco externo.\nInstalar en un disco externo/USB puede crashear la consola.\nUsa el HDD interno (Hdd1:).";
            }
            else
            {
                lblDriveInfo.ForeColor = Green;
                lblDriveInfo.Text = driveName + " -> HDD interno detectado (Fixed).\nCorrecto: aqui es donde debe ir AnyLink 360.";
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
                    selectedSlot = idx - 1; // 0 -> -1 (auto); 1..5 -> plugin1..plugin5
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
            progress = new ProgressBar { Location = new Point(8, 45), Width = 600, Height = 26, Style = ProgressBarStyle.Continuous };
            lblLog = new Label
            {
                Location = new Point(8, 90), Size = new Size(600, 210), ForeColor = Color.LightGray,
                AutoSize = false
            };
            pages[3] = WrapPage(new Control[] { lblP4Title, progress, lblLog });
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
                    if (string.IsNullOrEmpty(ftpHost)) { MessageBox.Show("Introduce la IP de la Xbox."); return; }
                }
                else
                {
                    if (cmbDrive.SelectedIndex < 0) { MessageBox.Show("Elige una unidad."); return; }
                    string driveName = cmbDrive.SelectedItem.ToString().Substring(0, 2);
                    var di = new DriveInfo(driveName);
                    string cls = ClassifyDrive(di);
                    if (cls == "usb" || cls == "external")
                    {
                        var r = MessageBox.Show(
                            "El destino " + driveName + " NO es el HDD interno.\n\nInstalar en USB o disco externo puede CRASHEAR la consola.\n\nSi no tienes el HDD interno, no podras instalarlo de forma segura.\n\nQuieres continuar de todos modos (bajo tu riesgo)?",
                            "Advertencia", MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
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
        }

        private void ReadLaunchIni()
        {
            launchRaw = "";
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
                        ftpRootPath = root;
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
            try
            {
                // SIEMPRE limpiar la configuracion anterior (config/remap/kbm/log)
                // para que el plugin arranque con valores por defecto y no arrastre
                // ajustes que causan fallos (mandos no detectados, bloqueos, etc.).
                // Sin pedir confirmacion.
                CleanOldInstallation();
                Log("Configuracion anterior borrada (el plugin usara valores por defecto).");

                Log("Iniciando instalacion...");
                string xex = rbRgh.Checked
                    ? Path.Combine(baseDir, "AnyLink360_RGH.xex")
                    : Path.Combine(baseDir, "AnyLink360_XeUnshackle.xex");
                if (!File.Exists(xex)) { Log("ERROR: no se encontro " + Path.GetFileName(xex) + " junto al instalador."); return; }

                // Carpetas
                string[] dirs = {
                    "Apps", "Apps/AnyLink 360 Manager", "Apps/AnyLink 360", "Apps/AnyLink 360/firmware",
                    "Aurora", "Aurora/Data", "Aurora/Data/GameData",
                    "Aurora/Data/GameData/FFFF3601_00000000", "Aurora/Data/GameData/FFFF3601_00000189"
                };
                foreach (var d in dirs) { EnsureDir(d); }

                // Quitar conflictos
                if (chkRemove.Checked && conflicts.Count > 0)
                {
                    RemoveConflicts();
                    Log("Se quitaron " + conflicts.Count + " plugin(s) conflictivos de launch.ini.");
                }

                // Plugin
                Log("Copiando plugin (AnyLink360.xex)...");
                PutFile(xex, "AnyLink360.xex");

                // Manager
                string mgr = Path.Combine(baseDir, "Apps", "AnyLink 360 Manager", "default.xex");
                if (File.Exists(mgr))
                {
                    Log("Copiando Manager (reemplaza el anterior)...");
                    try
                    {
                        PutFile(mgr, "Apps/AnyLink 360 Manager/default.xex");
                        Log("Manager instalado.");
                    }
                    catch (Exception ex)
                    {
                        Log("AVISO: no se pudo copiar el Manager: " + ex.Message);
                    }
                }
                else
                {
                    Log("AVISO: Manager no encontrado junto al instalador (Apps\\AnyLink 360 Manager\\default.xex).");
                }

                // Aurora assets
                string aurora = Path.Combine(baseDir, "Aurora");
                if (Directory.Exists(aurora))
                {
                    Log("Copiando assets de Aurora...");
                    foreach (var f in Directory.GetFiles(aurora, "*", SearchOption.AllDirectories))
                    {
                        string rel = f.Substring(aurora.Length + 1).Replace('\\', '/');
                        if (rel.Contains("FFFF3601_00000189")) continue; // no copiar assets viejos
                        PutFile(f, "Aurora/" + rel);
                    }
                }

                // Firmware
                string fw = Path.Combine(baseDir, "firmware");
                if (Directory.Exists(fw))
                {
                    Log("Copiando firmware Bluetooth...");
                    foreach (var f in Directory.GetFiles(fw))
                    {
                        PutFile(f, "Apps/AnyLink 360/firmware/" + Path.GetFileName(f));
                    }
                }

                // launch.ini
                RegisterPlugin();
                Log("Instalacion completada. Reinicia la consola.");
                progress.Value = 100;
            }
            catch (Exception ex)
            {
                Log("ERROR: " + ex.Message);
            }
        }

        private void RemoveConflicts()
        {
            var keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                if (l.IndexOf("UsbdSecPatch.xex", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    l.IndexOf("hiddriver", StringComparison.OrdinalIgnoreCase) >= 0) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());
        }

        private void RegisterPlugin()
        {
            // Slot objetivo: -1 = auto (primer vacio), 1..5 = manual.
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
                Log("AVISO: no hay slot libre (plugin1..plugin5 ocupados). Anadelo a mano.");
                PutText("launch.ini", launchRaw);
                return;
            }

            // Quitar la linea existente del slot elegido (si la hay), para reemplazarla.
            var keep = new List<string>();
            foreach (var line in launchRaw.Split('\n'))
            {
                string l = line.TrimEnd('\r');
                if (System.Text.RegularExpressions.Regex.IsMatch(l, @"(?i)^\s*plugin" + target + @"\s*=")) continue;
                keep.Add(l);
            }
            launchRaw = string.Join("\r\n", keep.ToArray());

            // Insertar la nueva linea.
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
            Log("AnyLink360.xex registrado en el slot plugin" + target + ".");
            PutText("launch.ini", launchRaw);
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
            // Borra SIEMPRE la configuracion anterior (config/remap/kbm/log) para
            // que el plugin arranque limpio con valores por defecto. Funciona en
            // disco montado Y por FTP.
            string[] cfgFiles = { "config.ini", "remap.ini", "kbm.ini", "AnyLink360.log" };
            if (useFtp)
            {
                foreach (var f in cfgFiles)
                {
                    try { FtpDeleteFile(ftpRootPath + "/Apps/AnyLink 360/" + f); } catch { }
                }
            }
            else
            {
                string cfgDir = Path.Combine(driveRoot, "Apps", "AnyLink 360");
                foreach (var f in cfgFiles)
                {
                    string p = Path.Combine(cfgDir, f);
                    try { if (File.Exists(p)) File.Delete(p); } catch { }
                }
                // Borrar assets viejos de Aurora (solo se deja FFFF3601_00000000)
                string oldAssets = Path.Combine(driveRoot, "Aurora", "Data", "GameData", "FFFF3601_00000189");
                try { if (Directory.Exists(oldAssets)) Directory.Delete(oldAssets, true); } catch { }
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

        private void FtpUpload(string path, byte[] data)
        {
            var req = (FtpWebRequest)WebRequest.Create("ftp://" + ftpHost + path);
            req.Credentials = new NetworkCredential(ftpUser, ftpPass);
            req.Method = WebRequestMethods.Ftp.UploadFile;
            req.UseBinary = true;
            req.UsePassive = true;
            req.KeepAlive = false;
            req.ContentLength = data.Length;
            using (var s = req.GetRequestStream()) s.Write(data, 0, data.Length);
            using (var r = (FtpWebResponse)req.GetResponse()) { }
        }

        private byte[] FtpDownload(string path)
        {
            var req = (FtpWebRequest)WebRequest.Create("ftp://" + ftpHost + path);
            req.Credentials = new NetworkCredential(ftpUser, ftpPass);
            req.Method = WebRequestMethods.Ftp.DownloadFile;
            req.UseBinary = true;
            req.UsePassive = true;
            req.KeepAlive = false;
            using (var resp = (FtpWebResponse)req.GetResponse())
            using (var ms = new MemoryStream())
            {
                resp.GetResponseStream().CopyTo(ms);
                return ms.ToArray();
            }
        }

        private void FtpCommand(string path, string method)
        {
            var req = (FtpWebRequest)WebRequest.Create("ftp://" + ftpHost + path);
            req.Credentials = new NetworkCredential(ftpUser, ftpPass);
            req.Method = method;
            req.UseBinary = true;
            req.UsePassive = true;
            req.KeepAlive = false;
            using (var r = (FtpWebResponse)req.GetResponse()) { }
        }

        private void FtpDeleteFile(string path)
        {
            var req = (FtpWebRequest)WebRequest.Create("ftp://" + ftpHost + path);
            req.Credentials = new NetworkCredential(ftpUser, ftpPass);
            req.Method = WebRequestMethods.Ftp.DeleteFile;
            req.UseBinary = true;
            req.UsePassive = true;
            req.KeepAlive = false;
            try { using (var r = (FtpWebResponse)req.GetResponse()) { } } catch { }
        }

        private void Log(string text)
        {
            lblLog.Text = (lblLog.Text + "\r\n" + text).TrimStart('\r', '\n');
            if (progress.Value < 95) progress.Value += 10;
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
