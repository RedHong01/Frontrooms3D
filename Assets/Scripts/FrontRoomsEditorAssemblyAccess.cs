#if UNITY_EDITOR && !UNITY_EDITOR_OSX && !UNITY_STANDALONE_OSX
// The GlassRT source grants the same access when its macOS code is compiled.
[assembly: System.Runtime.CompilerServices.InternalsVisibleTo("Assembly-CSharp-Editor")]
#endif
