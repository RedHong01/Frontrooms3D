using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Security.Cryptography;
using UnityEngine;
using UnityEngine.Rendering;

public static class FrontRoomsUnrealFoilMeshCapture
{
    [Serializable] sealed class Stream
    {
        public string encoding, bytes, sha256;
        public int count, dimensions;
    }

    [Serializable] sealed class Attribute
    {
        public string name, format;
        public int dimension, stream;
    }

    [Serializable] sealed class Section
    {
        public string slot, topology;
        public int indexStart,indexCount,baseVertex,firstVertex,vertexCount;
        public Stream indices;
    }

    [Serializable] sealed class Part
    {
        public string id,displayName,tier,indexFormat;
        public int vertexCount;
        public bool cached, usedInTier, castsShadow;
        public Vector3 minimum,maximum;
        public Stream position,normal,tangent,uv0;
        public Attribute[] vertexAttributes;
        public Section[] sections;
    }

    [Serializable] sealed class Scalar
    {
        public string name, propertyType;
        public float value;
    }

    [Serializable] sealed class Swatch
    {
        public string name, propertyType, propertyFlags;
        public Color raw, linear;
        public Vector4 rawVector;
    }

    [Serializable] sealed class Finish
    {
        public string role, name, shader;
        public string[] keywords;
        public Scalar[] scalars;
        public Swatch[] colors;
    }

    [Serializable] sealed class Output
    {
        public string schema = "frontrooms.unity.window-foil-meshes";
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion, colorSpace, configuredColorSpace, graphicsDevice, foilSourceSha256;
        public string axis = "Unity local metres (+X toward the frame, +Y up, +Z toward the room); original clockwise triangles";
        public float heroLodScreenHeight, liteLodScreenHeight, clipCullMetres;
        public Part[] parts;
        public Finish[] materials;
    }

    static readonly string[] Fields = { "block", "contactSwitch", "magnet", "terminal", "clip" };
    static readonly string[][] Slots = {
        new[] { "Plastic", "Clamp", "SlotInk", "TapeOnBlock", "Copper" },
        new[] { "Plastic", "Clamp", "SlotInk" },
        new[] { "Plastic", "Clamp", "SlotInk" },
        new[] { "Plastic", "Clamp", "SlotInk", "Copper" },
        new[] { "Plastic", "Clamp" }
    };
    static readonly string[] Finishes = { "Plastic", "Clamp", "SlotInk", "TapeOnBlock", "LeadPvc", "Copper" };

    const BindingFlags PrivateStatic = BindingFlags.Static | BindingFlags.NonPublic;
    const BindingFlags PublicInstance = BindingFlags.Instance | BindingFlags.Public;

    public static void Run()
    {
        var dir = Argument("-frontRoomsFoilMeshOutput");
        var rev = Argument("-frontRoomsFoilSourceCommit");
        var ownSource = Path.Combine(Application.dataPath,"Scripts","Rendering","Glass","FrontRoomsWindowFoil.cs");
        var output = new Output {
            sourceCommit=rev, unityVersion=Application.unityVersion,
            colorSpace=QualitySettings.activeColorSpace.ToString(), configuredColorSpace=QualitySettings.desiredColorSpace.ToString(),
            graphicsDevice=SystemInfo.graphicsDeviceType.ToString(), foilSourceSha256=Sha(File.ReadAllBytes(ownSource))
        };
        var foil = Assembly.Load("Assembly-CSharp").GetType("FrontRoomsWindowFoil",true);
        var partType = foil.GetNestedType("Parts",BindingFlags.NonPublic) ?? throw new InvalidOperationException("No authored Parts cache.");
        var forTier = partType.GetMethod("For",BindingFlags.Public | BindingFlags.Static) ?? throw new InvalidOperationException("No Parts.For.");
        output.heroLodScreenHeight = Constant(foil,"HeroLodHeight");
        output.liteLodScreenHeight = Constant(foil,"LiteLodHeight");
        output.clipCullMetres = Constant(foil,"ClipCullMetres");

        var parts = new List<Part>();
        foreach (var phone in new[] { false,true })
        {
            var args = new object[] { phone };
            object cached = forTier.Invoke(null,args);
            if (!ReferenceEquals(cached,forTier.Invoke(null,args))) throw new InvalidOperationException("Parts.For did not reuse its cache.");
            for (var i=0;i<Fields.Length;i++)
            {
                var field = partType.GetField(Fields[i],PublicInstance) ?? throw new InvalidOperationException(Fields[i]);
                var mesh = field.GetValue(cached) as Mesh ?? throw new InvalidOperationException(Fields[i] + " mesh missing.");
                parts.Add(ExportPart(Fields[i],mesh,Slots[i],phone));
            }
        }
        output.parts=parts.ToArray();
        var materials = new List<Finish>();
        foreach (var role in Finishes)
        {
            var property = foil.GetProperty(role,PrivateStatic) ?? throw new InvalidOperationException(role);
            var material = property.GetValue(null,null) as Material ?? throw new InvalidOperationException(role + " material missing.");
            materials.Add(ExportFinish(role,material));
        }
        output.materials=materials.ToArray();

        Directory.CreateDirectory(dir);
        var json=Path.Combine(dir,"window-foil-meshes.json");
        File.WriteAllText(json,JsonUtility.ToJson(output,true) + "\n",new System.Text.UTF8Encoding(false));
        foreach(var part in output.parts)
        {
            var triangles=0;
            foreach(var section in part.sections) triangles+=section.indexCount/3;
            Debug.Log($"[FoilMeshCapture] {part.tier}/{part.id}: {part.vertexCount} vertices, {triangles} triangles, {part.sections.Length} sections, source drawn={part.usedInTier}.");
        }
        Debug.Log($"[FoilMeshCapture] 10 actual meshes, {output.materials.Length} source materials, {output.unityVersion}, {output.colorSpace}, {output.graphicsDevice}, SHA256 {Sha(File.ReadAllBytes(json))}.");
    }

    static Part ExportPart(string id,Mesh mesh,string[] slots,bool phone)
    {
        var vertices=mesh.vertices;
        var normals=mesh.normals;
        var tangents=mesh.tangents;
        var uv=mesh.uv;
        if (mesh.vertexCount==0 || normals.Length!=vertices.Length || tangents.Length!=vertices.Length ||
            uv.Length!=vertices.Length || slots.Length!=mesh.subMeshCount)
            throw new InvalidOperationException(id + " malformed source mesh.");
        var attributes=Array.ConvertAll(mesh.GetVertexAttributes(), a =>
            new Attribute { name=a.attribute.ToString(),format=a.format.ToString(),dimension=a.dimension,stream=a.stream });
        var sections=new Section[mesh.subMeshCount];
        for (var i=0;i<sections.Length;i++)
        {
            var sub=mesh.GetSubMesh(i);
            var indices=mesh.GetIndices(i,false);
            if (sub.topology!=MeshTopology.Triangles || indices.Length!=sub.indexCount || indices.Length%3!=0)
                throw new InvalidOperationException(id + " non-triangular submesh.");
            foreach(var index in indices)
                if (index+sub.baseVertex<0 || index+sub.baseVertex>=mesh.vertexCount) throw new InvalidOperationException(id+" invalid index.");
            sections[i]=new Section {
                slot=slots[i],topology=sub.topology.ToString(),indexStart=sub.indexStart,indexCount=sub.indexCount,
                baseVertex=sub.baseVertex,firstVertex=sub.firstVertex,vertexCount=sub.vertexCount,
                indices=Encode(indices.Length,1,"i32-le-base64",w => { foreach(var v in indices) w.Write(v); })
            };
        }
        return new Part {
            id=id, displayName=mesh.name, tier=phone ? "phone" : "desktop",
            indexFormat=mesh.indexFormat.ToString(),vertexCount=mesh.vertexCount,cached=true,
            usedInTier=!phone || id!="clip",castsShadow=!phone && id!="clip",
            minimum=mesh.bounds.min,maximum=mesh.bounds.max,vertexAttributes=attributes,sections=sections,
            position=Encode(vertices.Length,3,"f32-le-base64",w => { foreach(var v in vertices) { w.Write(v.x); w.Write(v.y); w.Write(v.z); } }),
            normal=Encode(normals.Length,3,"f32-le-base64",w => { foreach(var v in normals) { w.Write(v.x); w.Write(v.y); w.Write(v.z); } }),
            tangent=Encode(tangents.Length,4,"f32-le-base64",w => { foreach(var v in tangents) { w.Write(v.x); w.Write(v.y); w.Write(v.z); w.Write(v.w); } }),
            uv0=Encode(uv.Length,2,"f32-le-base64",w => { foreach(var v in uv) { w.Write(v.x); w.Write(v.y); } })
        };
    }

    static Finish ExportFinish(string role,Material material)
    {
        var shader=material.shader;
        var colors=new List<Swatch>();
        var scalars=new List<Scalar>();
        for(var i=0;i<shader.GetPropertyCount();++i)
        {
            var name=shader.GetPropertyName(i);
            var type=shader.GetPropertyType(i);
            if (type==ShaderPropertyType.Color)
            {
                var value=material.GetColor(name);
                colors.Add(new Swatch { name=name,propertyType=type.ToString(),propertyFlags=shader.GetPropertyFlags(shader.FindPropertyIndex(name)).ToString(),raw=value,linear=value.linear,rawVector=material.GetVector(name) });
            }
            if (type==ShaderPropertyType.Float || type==ShaderPropertyType.Range)
                scalars.Add(new Scalar { name=name,propertyType=type.ToString(),value=material.GetFloat(name) });
        }
        return new Finish { role=role,name=material.name,shader=shader.name,keywords=material.shaderKeywords,
            colors=colors.ToArray(),scalars=scalars.ToArray() };
    }

    static Stream Encode(int count,int dimensions,string encoding,Action<BinaryWriter> write)
    {
        using(var bytes=new MemoryStream(count*dimensions*4))
        {
            using(var output=new BinaryWriter(bytes))
            {
                write(output);
                var data=bytes.ToArray();
                if(data.Length!=count*dimensions*4) throw new InvalidOperationException("Stream byte length changed.");
                return new Stream { encoding=encoding,count=count,dimensions=dimensions,bytes=Convert.ToBase64String(data),sha256=Sha(data) };
            }
        }
    }

    static float Constant(Type type,string name)
    {
        return (float)(type.GetField(name,BindingFlags.Public|PrivateStatic)?.GetRawConstantValue() ??
            throw new InvalidOperationException("Missing source constant " + name));
    }

    static string Sha(byte[] data)
    {
        using(var hash=SHA256.Create()) return BitConverter.ToString(hash.ComputeHash(data)).Replace("-","").ToLowerInvariant();
    }

    static string Argument(string name)
    {
        var args=Environment.GetCommandLineArgs();
        var i=Array.IndexOf(args,name);
        if(i<0 || i+1>=args.Length) throw new ArgumentException(name);
        return args[i+1];
    }
}
