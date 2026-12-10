using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Text;

/// <summary>
/// A small JSON writer for the run log (run.json, survey.json): null, string, bool, int, long, float, double, enums (as
/// their names), IDictionary&lt;string, object&gt; and IList. No reflection, so nothing breaks under IL2CPP stripping.
/// NaN and infinities are written as null. ASCII output: other characters are escaped as \uXXXX.
/// </summary>
public static class FrontRoomsRunLogJson
{
    public static string Write(object value)
    {
        var sb = new StringBuilder(2048);
        Append(sb, value, 0);
        return sb.ToString();
    }

    static void Append(StringBuilder sb, object v, int depth)
    {
        if (v == null || depth > 16) { sb.Append("null"); return; }
        var s = v as string;
        if (s != null) { Str(sb, s); return; }
        if (v is bool) { sb.Append((bool)v ? "true" : "false"); return; }
        if (v is int) { sb.Append(((int)v).ToString(CultureInfo.InvariantCulture)); return; }
        if (v is long) { sb.Append(((long)v).ToString(CultureInfo.InvariantCulture)); return; }
        if (v is float) { Num(sb, (float)v); return; }
        if (v is double) { Num(sb, (double)v); return; }
        if (v is Enum) { Str(sb, v.ToString()); return; }
        var map = v as IDictionary<string, object>;
        if (map != null)
        {
            sb.Append('{');
            bool first = true;
            foreach (var kv in map)
            {
                if (!first) sb.Append(',');
                first = false;
                Str(sb, kv.Key);
                sb.Append(':');
                Append(sb, kv.Value, depth + 1);
            }
            sb.Append('}');
            return;
        }
        var list = v as IList;
        if (list != null)
        {
            sb.Append('[');
            for (int i = 0; i < list.Count; i++)
            {
                if (i > 0) sb.Append(',');
                Append(sb, list[i], depth + 1);
            }
            sb.Append(']');
            return;
        }
        Str(sb, v.ToString());
    }

    static void Num(StringBuilder sb, double d)
    {
        if (double.IsNaN(d) || double.IsInfinity(d)) { sb.Append("null"); return; }
        sb.Append(d.ToString("0.####", CultureInfo.InvariantCulture));
    }

    static void Str(StringBuilder sb, string s)
    {
        sb.Append('"');
        for (int i = 0; i < s.Length; i++)
        {
            char c = s[i];
            switch (c)
            {
                case '"': sb.Append("\\\""); break;
                case '\\': sb.Append("\\\\"); break;
                case '\n': sb.Append("\\n"); break;
                case '\r': sb.Append("\\r"); break;
                case '\t': sb.Append("\\t"); break;
                default:
                    if (c < 0x20 || c > 0x7e) sb.Append("\\u").Append(((int)c).ToString("x4", CultureInfo.InvariantCulture));
                    else sb.Append(c);
                    break;
            }
        }
        sb.Append('"');
    }
}
