// Instalador de ManagerCreadores: un solo setup.exe con el juego adentro (recurso juego.zip).
// Se compila con el csc que trae Windows (.NET Framework 4.x); ver hacer_setup.ps1.
// Hace lo mismo que Instalar.bat: copia el juego, conserva saves y football.config, crea los accesos directos.
using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Threading.Tasks;
using System.Windows.Forms;

class Setup : Form {
  static readonly Color Gold = Color.FromArgb(232, 190, 80), Back = Color.FromArgb(14, 18, 28);
  TextBox dir = new TextBox();
  Button change = new Button(), go = new Button(), cancel = new Button();
  CheckBox desk = new CheckBox(), play = new CheckBox();
  ProgressBar bar = new ProgressBar();
  Label status = new Label();
  bool busy, done;

  [STAThread]
  static int Main(string[] args) {
    // setup.exe /S <carpeta> [<carpeta de accesos>]: instala sin ventana (para probarlo)
    if (args.Length >= 2 && args[0] == "/S") {
      Extract(args[1], null);
      if (args.Length >= 3) Shortcut(args[2], args[1]);
      return 0;
    }
    Application.EnableVisualStyles();
    if (args.Length == 2 && args[0] == "/captura") { // foto de la ventana, para revisarla sin abrirla
      var f = new Setup { StartPosition = FormStartPosition.Manual, Location = new Point(-3000, -3000), ShowInTaskbar = false };
      f.Show();
      Application.DoEvents();
      var b = new Bitmap(f.Width, f.Height);
      f.DrawToBitmap(b, new Rectangle(0, 0, b.Width, b.Height));
      b.Save(args[1]);
      return 0;
    }
    Application.Run(new Setup());
    return 0;
  }

  Setup() {
    Text = "Instalar ManagerCreadores";
    ClientSize = new Size(560, 340);
    FormBorderStyle = FormBorderStyle.FixedDialog;
    MaximizeBox = false;
    StartPosition = FormStartPosition.CenterScreen;
    Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
    BackColor = Back;
    ForeColor = Color.White;
    Font = new Font("Segoe UI", 10);

    var logo = new PictureBox { Image = Image.FromStream(Res("logo.png")), SizeMode = PictureBoxSizeMode.Zoom, Bounds = new Rectangle(24, 22, 116, 116) };
    var title = new Label { Text = "MANAGER CREADORES", Font = new Font("Segoe UI", 20, FontStyle.Bold), ForeColor = Gold, Bounds = new Rectangle(156, 30, 390, 44) };
    var sub = new Label { Text = "Este asistente instala el juego. Si ya lo tenías instalado, tus partidas guardadas y tu configuración se conservan.", Bounds = new Rectangle(158, 78, 380, 62) };
    var where = new Label { Text = "Carpeta:", Bounds = new Rectangle(22, 161, 76, 24) };
    dir.Bounds = new Rectangle(100, 158, 330, 26);
    dir.ForeColor = Color.Black;
    dir.Text = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ManagerCreadores");
    Style(change, "Cambiar...", new Rectangle(440, 156, 100, 30), false);
    change.Click += (s, e) => {
      var f = new FolderBrowserDialog { SelectedPath = dir.Text, Description = "Elegí dónde instalar ManagerCreadores" };
      if (f.ShowDialog(this) == DialogResult.OK) dir.Text = Path.Combine(f.SelectedPath, "ManagerCreadores");
    };
    desk.Text = "Crear acceso directo en el escritorio";
    desk.Checked = true;
    desk.Bounds = new Rectangle(22, 196, 400, 26);
    bar.Bounds = new Rectangle(22, 238, 518, 18);
    status.Bounds = new Rectangle(22, 260, 518, 24);
    status.ForeColor = Color.Silver;
    play.Text = "Jugar ahora";
    play.Checked = true;
    play.Visible = false;
    play.Bounds = new Rectangle(22, 298, 200, 26);
    Style(go, "Instalar", new Rectangle(320, 292, 110, 34), true);
    Style(cancel, "Cancelar", new Rectangle(440, 292, 100, 34), false);
    go.Click += Go;
    cancel.Click += (s, e) => Close();
    FormClosing += (s, e) => { if (busy) e.Cancel = true; }; // a mitad de la copia no se puede cerrar
    Controls.AddRange(new Control[] { logo, title, sub, where, dir, change, desk, bar, status, play, go, cancel });
    AcceptButton = go;
    ActiveControl = go; // que la carpeta no arranque seleccionada
  }

  static void Style(Button b, string text, Rectangle r, bool main) {
    b.Text = text;
    b.Bounds = r;
    b.FlatStyle = FlatStyle.Flat;
    b.FlatAppearance.BorderColor = Gold;
    b.BackColor = main ? Gold : Color.FromArgb(30, 36, 50);
    b.ForeColor = main ? Back : Color.White;
    if (main) b.Font = new Font("Segoe UI", 10, FontStyle.Bold);
  }

  static Stream Res(string name) { return Assembly.GetExecutingAssembly().GetManifestResourceStream(name); }

  async void Go(object s, EventArgs e) {
    string dest = dir.Text.Trim();
    if (done) {
      if (play.Checked) Process.Start(new ProcessStartInfo(Path.Combine(dest, "ManagerCreadores.exe")) { WorkingDirectory = dest });
      Close();
      return;
    }
    if (dest == "") return;
    bool shortcut = desk.Checked;
    busy = true;
    go.Enabled = change.Enabled = dir.Enabled = desk.Enabled = cancel.Enabled = false;
    try {
      await Task.Run(() => Extract(dest, (pct, name) => BeginInvoke((Action)(() => { bar.Value = pct; status.Text = "Copiando " + name; }))));
      Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.Programs), dest);
      if (shortcut) Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), dest);
      bar.Value = 100;
      status.Text = "Listo: ManagerCreadores quedó instalado.";
      done = true;
      go.Text = "Terminar";
      play.Visible = true;
      go.Enabled = true;
    } catch (Exception ex) {
      MessageBox.Show(this, "No se pudo instalar:\n" + ex.Message + "\n\nSi el juego está abierto, cerralo y probá de nuevo.", "ManagerCreadores", MessageBoxButtons.OK, MessageBoxIcon.Error);
      status.Text = "";
      go.Enabled = change.Enabled = dir.Enabled = desk.Enabled = cancel.Enabled = true;
    }
    busy = false;
  }

  static void Extract(string dest, Action<int, string> progress) {
    using (var zip = new ZipArchive(Res("juego.zip"))) {
      var files = zip.Entries.Where(x => x.Name != "").ToList();
      long total = Math.Max(1, files.Sum(x => x.Length)), copied = 0;
      foreach (var en in files) {
        string rel = en.FullName.Replace('/', '\\'), path = Path.Combine(dest, rel);
        copied += en.Length;
        if (rel.Equals("football.config", StringComparison.OrdinalIgnoreCase) && File.Exists(path)) continue; // la configuración del jugador se conserva
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        en.ExtractToFile(path, true);
        if (progress != null) progress((int)(copied * 100 / total), rel);
      }
    }
  }

  static void Shortcut(string folder, string dest) {
    Type t = Type.GetTypeFromProgID("WScript.Shell");
    object sh = Activator.CreateInstance(t);
    object lnk = t.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, sh, new object[] { Path.Combine(folder, "ManagerCreadores.lnk") });
    Type lt = lnk.GetType();
    lt.InvokeMember("TargetPath", BindingFlags.SetProperty, null, lnk, new object[] { Path.Combine(dest, "ManagerCreadores.exe") });
    lt.InvokeMember("WorkingDirectory", BindingFlags.SetProperty, null, lnk, new object[] { dest });
    lt.InvokeMember("Save", BindingFlags.InvokeMethod, null, lnk, null);
  }
}
