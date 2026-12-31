// Reads the files out of a disc image, for install.ps1. The image is only ever read.
// Windows' own compiler has to understand this, so it is old C#.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

public class DiscFile { public string Name; public long Sector; public long Size; }

public class DiscImage : IDisposable
{
    FileStream image;
    int sectorSize, dataAt;
    public List<DiscFile> Files = new List<DiscFile>();

    // The .bin that a .cue file names. It may have been renamed together with the .cue.
    public static string FromCue(string cue)
    {
        string folder = Path.GetDirectoryName(Path.GetFullPath(cue));
        foreach (string raw in File.ReadAllLines(cue))
        {
            string line = raw.Trim();
            if (!line.StartsWith("FILE ", StringComparison.OrdinalIgnoreCase)) continue;
            string name = line.Substring(5).Trim();
            if (name.StartsWith("\"") && name.IndexOf('"', 1) > 0) name = name.Substring(1, name.IndexOf('"', 1) - 1);
            else if (name.LastIndexOf(' ') > 0) name = name.Substring(0, name.LastIndexOf(' '));
            string[] places = { Path.Combine(folder, name), Path.Combine(folder, Path.GetFileName(name)), Path.ChangeExtension(Path.GetFullPath(cue), ".bin") };
            foreach (string place in places) if (File.Exists(place)) return place;
            throw new Exception("the .cue belongs to \"" + name + "\", but that file is not next to it");
        }
        throw new Exception("this .cue does not name a .bin");
    }

    public DiscImage(string path)
    {
        image = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite, 1 << 20);
        try
        {
            // Bytes in one sector, and where its data starts: .iso, then the kinds of .bin.
            int[][] kinds = { new[] { 2048, 0 }, new[] { 2352, 24 }, new[] { 2352, 16 }, new[] { 2336, 8 }, new[] { 2448, 24 }, new[] { 2448, 16 } };
            byte[] first = null;
            foreach (int[] kind in kinds)
            {
                sectorSize = kind[0]; dataAt = kind[1];
                if ((16L + 1) * sectorSize > image.Length) continue;
                first = Read(16, 2048);
                if (Encoding.ASCII.GetString(first, 1, 5) == "CD001") break;
                first = null;
            }
            if (first == null) throw new Exception("this file is not a disc image that can be read (a damaged or compressed one?)");
            Folder(BitConverter.ToUInt32(first, 156 + 2), BitConverter.ToUInt32(first, 156 + 10), "", 0);
        }
        catch { image.Dispose(); throw; }
    }

    byte[] Read(long sector, int count)
    {
        byte[] data = new byte[count];
        int done = 0;
        while (done < count)
        {
            image.Position = sector++ * sectorSize + dataAt;
            int want = Math.Min(2048, count - done);
            for (int got = 0; got < want; )
            {
                int n = image.Read(data, done + got, want - got);
                if (n <= 0) throw new Exception("the disc image ends too early. The copy is not complete");
                got += n;
            }
            done += want;
        }
        return data;
    }

    void Folder(long sector, long size, string path, int depth)
    {
        if (depth > 16 || size > 1 << 24) throw new Exception("the list of files on this disc image is damaged");
        byte[] list = Read(sector, (int)size);
        for (int at = 0; at < list.Length; )
        {
            int length = list[at];
            if (length == 0) { at = (at / 2048 + 1) * 2048; continue; } // entries do not go over a sector's end
            if (length < 34 || at + length > list.Length || 33 + list[at + 32] > length) throw new Exception("the list of files on this disc image is damaged");
            string name = Encoding.ASCII.GetString(list, at + 33, list[at + 32]);
            long where = BitConverter.ToUInt32(list, at + 2), bytes = BitConverter.ToUInt32(list, at + 10);
            bool folder = (list[at + 25] & 2) != 0;
            at += length;
            if (name == "\0" || name == "\x01") continue; // the folder itself and the one above
            if (name.IndexOf(';') >= 0) name = name.Substring(0, name.IndexOf(';'));
            name = name.TrimEnd('.');
            if (name.Length == 0 || name.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0) throw new Exception("the list of files on this disc image is damaged");
            if (folder) Folder(where, bytes, path + name + "\\", depth + 1);
            else Files.Add(new DiscFile { Name = path + name, Sector = where, Size = bytes });
        }
    }

    public DiscFile Find(string name)
    {
        foreach (DiscFile file in Files) if (string.Equals(file.Name, name, StringComparison.OrdinalIgnoreCase)) return file;
        return null;
    }
    public string Text(string name) { DiscFile file = Find(name); return file == null ? "" : Encoding.ASCII.GetString(Read(file.Sector, (int)Math.Min(file.Size, 65536))); }

    public void Extract(DiscFile file, string to)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(to));
        const int most = 512;
        byte[] raw = new byte[sectorSize * most], data = new byte[2048 * most];
        using (FileStream output = new FileStream(to, FileMode.Create, FileAccess.Write))
        {
            long left = file.Size;
            image.Position = file.Sector * sectorSize;
            while (left > 0)
            {
                int sectors = (int)Math.Min(most, (left + 2047) / 2048), got = 0, count = 0;
                while (got < sectors * sectorSize)
                {
                    int n = image.Read(raw, got, sectors * sectorSize - got);
                    if (n <= 0) throw new Exception("the disc image ends in the middle of " + file.Name + ". The copy is not complete");
                    got += n;
                }
                for (int i = 0; i < sectors; i++, count += 2048) Buffer.BlockCopy(raw, i * sectorSize + dataAt, data, count, 2048);
                count = (int)Math.Min(left, count);
                output.Write(data, 0, count);
                left -= count;
            }
        }
    }
    public void Dispose() { image.Dispose(); }
}

public static class Sources
{
    static bool Same(string a, string b)
    {
        if (!File.Exists(b) || new FileInfo(a).Length != new FileInfo(b).Length) return false;
        byte[] x = File.ReadAllBytes(a), y = File.ReadAllBytes(b);
        for (int i = 0; i < x.Length; i++) if (x[i] != y[i]) return false;
        return true;
    }
    // Copies only what is different, so that a second time compiles little. Gives back how many files that were.
    public static int Copy(string[] files, string folder)
    {
        int changed = 0;
        foreach (string file in files)
        {
            string to = Path.Combine(folder, Path.GetFileName(file));
            if (Same(file, to)) continue;
            File.Copy(file, to, true);
            changed++;
        }
        return changed;
    }
}
