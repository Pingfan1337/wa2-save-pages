using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Text.RegularExpressions;
using System.Windows.Forms;

public static class CopyTo100 {
    const string Title = "WHITE ALBUM2 · 复制到前 100 格";

    // Only write a complete, verified copy. File.Move fails on a race for the slot.
    public static int Publish(string source, string folder) {
        if (!Regex.IsMatch(Path.GetFileName(source), @"^save_[1-9][0-9]{2}\.sav$", RegexOptions.IgnoreCase))
            throw new IOException("请选择 save_100.sav 至 save_999.sav 中的一份扩展存档。");
        byte[] data;
        using (var f = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read)) {
            if (f.Length != 348112) throw new IOException("存档大小不符合本版本，已停止复制。");
            using (var br = new BinaryReader(f)) data = br.ReadBytes(348112);
        }
        if (data.Length != 348112 || BitConverter.ToInt32(data,0) != 2)
            throw new IOException("存档头不符合本版本，已停止复制。");
        string target = null;
        int free = -1;
        for (int i = 99; i >= 0; --i) {
            string p = Path.Combine(folder,"save_" + i.ToString("00") + ".sav");
            if (!File.Exists(p)) {
                if (target == null && !Directory.Exists(p)) { target = p; free = i; }
            } else if (new FileInfo(p).Length == data.Length && data.SequenceEqual(File.ReadAllBytes(p))) {
                return i+1;
            }
        }
        if (free < 0) throw new IOException("前 100 格已满。请先将其中一个存档备份到其他目录并腾出该格，再重试。未覆盖任何文件。");
        string tmp = Path.Combine(folder,Guid.NewGuid().ToString("N")+".wa2tmp");
        bool owned = false;
        try {
            using (var f = new FileStream(tmp, FileMode.CreateNew, FileAccess.Write, FileShare.None)) {
                owned = true;
                f.Write(data,0,data.Length);
                f.Flush(true);
            }
            if (!data.SequenceEqual(File.ReadAllBytes(tmp))) throw new IOException("副本校验失败。");
            File.Move(tmp,target);
            owned = false;
            return free+1;
        } finally {
            if (owned) File.Delete(tmp);
        }
    }

    [STAThread]
    static void Main() {
        Application.EnableVisualStyles();
        try {
            string folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"Leaf","WHITE ALBUM2");
            if (!Directory.Exists(folder)) throw new IOException("未找到本篇存档目录。请先运行游戏。");
            using (var dialog = new OpenFileDialog()) {
                dialog.Title = Title + "  ·  选择一个扩展存档";
                dialog.InitialDirectory = folder;
                dialog.Filter = "扩展存档（文件编号比游戏格号小 1）|save_???.sav";
                if (dialog.ShowDialog() != DialogResult.OK) return;
                if (Process.GetProcessesByName("WA2").Length + Process.GetProcessesByName("WA2_chs").Length != 0)
                    throw new IOException("请先退出游戏，确保存档已写完。");
                int slot = Publish(dialog.FileName,folder);
                MessageBox.Show("原版可读取相同内容的位置为第 " + ((slot-1)/10+1) + " 页，第 " + slot +
                    " 格。\n源存档和已有存档均保留。",Title,MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
        } catch (Exception e) {
            MessageBox.Show(e.Message,Title,MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
    }
}
