using System.Collections.Generic;
using System.Globalization;
using System.Text;

/// <summary>
/// A small JSON reader for the phone screen's sidecar files in Resources/Phone (平面视觉 · 信息设计's package,
/// PHONE_SCREEN_SPEC.md section 10): PhoneStrip.json and PhoneIcons.json keep maps whose keys are language codes, digits
/// or icon names ("pt-BR", "0", "k_map"), which JsonUtility, the project's only JSON reader, cannot read (交互设计, 12-04).
/// Objects become Dictionary&lt;string, object&gt;, arrays List&lt;object&gt;, numbers double; strings, true, false and null
/// as themselves. Parse returns null on malformed input; the loaders warn once and the phone draws without that part.
/// </summary>
internal static class FrontRoomsPhoneJson
{
    public static object Parse(string text)
    {
        if (string.IsNullOrEmpty(text)) return null;
        var i = 0;
        object value;
        if (!Value(text, ref i, out value)) return null;
        Space(text, ref i);
        return i == text.Length ? value : null;
    }

    // ------------------------------------------------------------------ helpers for the loaders
    public static Dictionary<string, object> Obj(object node, string key)
    {
        var o = node as Dictionary<string, object>;
        object v;
        return o != null && o.TryGetValue(key, out v) ? v as Dictionary<string, object> : null;
    }

    public static List<object> Arr(object node, string key)
    {
        var o = node as Dictionary<string, object>;
        object v;
        return o != null && o.TryGetValue(key, out v) ? v as List<object> : null;
    }

    public static string Str(object node, string key, string fallback = null)
    {
        var o = node as Dictionary<string, object>;
        object v;
        return o != null && o.TryGetValue(key, out v) && v is string ? (string)v : fallback;
    }

    public static double Num(object node, string key, double fallback = 0)
    {
        var o = node as Dictionary<string, object>;
        object v;
        return o != null && o.TryGetValue(key, out v) && v is double ? (double)v : fallback;
    }

    /// <summary>An array of numbers as ints (rects [x, y, w, h], points [x, y]); null when it is not one.</summary>
    public static int[] Ints(object node)
    {
        var a = node as List<object>;
        if (a == null) return null;
        var r = new int[a.Count];
        for (var k = 0; k < a.Count; k++)
        {
            if (!(a[k] is double)) return null;
            r[k] = (int)System.Math.Round((double)a[k]);
        }
        return r;
    }

    /// <summary>An array of numbers as doubles; null when it is not one.</summary>
    public static double[] Doubles(object node)
    {
        var a = node as List<object>;
        if (a == null) return null;
        var r = new double[a.Count];
        for (var k = 0; k < a.Count; k++)
        {
            if (!(a[k] is double)) return null;
            r[k] = (double)a[k];
        }
        return r;
    }

    // ------------------------------------------------------------------ the reader
    static void Space(string s, ref int i)
    {
        while (i < s.Length && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++;
    }

    static bool Value(string s, ref int i, out object value)
    {
        value = null;
        Space(s, ref i);
        if (i >= s.Length) return false;
        var c = s[i];
        if (c == '{') return Object(s, ref i, out value);
        if (c == '[') return Array(s, ref i, out value);
        if (c == '"')
        {
            string str;
            if (!String(s, ref i, out str)) return false;
            value = str;
            return true;
        }
        if (c == 't') return Word(s, ref i, "true", true, out value);
        if (c == 'f') return Word(s, ref i, "false", false, out value);
        if (c == 'n') return Word(s, ref i, "null", null, out value);
        return Number(s, ref i, out value);
    }

    static bool Word(string s, ref int i, string word, object meaning, out object value)
    {
        value = meaning;
        if (string.CompareOrdinal(s, i, word, 0, word.Length) != 0) return false;
        i += word.Length;
        return true;
    }

    static bool Object(string s, ref int i, out object value)
    {
        var o = new Dictionary<string, object>();
        value = o;
        i++;
        Space(s, ref i);
        if (i < s.Length && s[i] == '}') { i++; return true; }
        while (true)
        {
            Space(s, ref i);
            string key;
            if (i >= s.Length || s[i] != '"' || !String(s, ref i, out key)) return false;
            Space(s, ref i);
            if (i >= s.Length || s[i] != ':') return false;
            i++;
            object v;
            if (!Value(s, ref i, out v)) return false;
            o[key] = v;
            Space(s, ref i);
            if (i >= s.Length) return false;
            if (s[i] == ',') { i++; continue; }
            if (s[i] == '}') { i++; return true; }
            return false;
        }
    }

    static bool Array(string s, ref int i, out object value)
    {
        var a = new List<object>();
        value = a;
        i++;
        Space(s, ref i);
        if (i < s.Length && s[i] == ']') { i++; return true; }
        while (true)
        {
            object v;
            if (!Value(s, ref i, out v)) return false;
            a.Add(v);
            Space(s, ref i);
            if (i >= s.Length) return false;
            if (s[i] == ',') { i++; continue; }
            if (s[i] == ']') { i++; return true; }
            return false;
        }
    }

    static bool String(string s, ref int i, out string value)
    {
        value = null;
        var sb = new StringBuilder();
        i++;
        while (i < s.Length)
        {
            var c = s[i++];
            if (c == '"') { value = sb.ToString(); return true; }
            if (c != '\\') { sb.Append(c); continue; }
            if (i >= s.Length) return false;
            var e = s[i++];
            switch (e)
            {
                case '"': sb.Append('"'); break;
                case '\\': sb.Append('\\'); break;
                case '/': sb.Append('/'); break;
                case 'b': sb.Append('\b'); break;
                case 'f': sb.Append('\f'); break;
                case 'n': sb.Append('\n'); break;
                case 'r': sb.Append('\r'); break;
                case 't': sb.Append('\t'); break;
                case 'u':
                    int code;
                    if (i + 4 > s.Length || !int.TryParse(s.Substring(i, 4), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                        return false;
                    sb.Append((char)code);
                    i += 4;
                    break;
                default: return false;
            }
        }
        return false;
    }

    static bool Number(string s, ref int i, out object value)
    {
        value = null;
        var start = i;
        while (i < s.Length && "+-0123456789.eE".IndexOf(s[i]) >= 0) i++;
        double d;
        if (i == start || !double.TryParse(s.Substring(start, i - start), NumberStyles.Float, CultureInfo.InvariantCulture, out d))
            return false;
        value = d;
        return true;
    }
}
