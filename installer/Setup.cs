using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Collections.Generic;
using System.Xml.Linq;
using System.Net;
using System.Drawing;
using System.Windows.Forms;
using System.Security.Cryptography;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

partial class Setup : Form {
    static XElement catalog = XElement.Load(Assembly.GetExecutingAssembly().GetManifestResourceStream("catalog.xml"));
    static XElement[] options = catalog.Elements("option").ToArray();
    static XElement[] parts = catalog.Elements("part").ToArray();
    static string Local { get { return AppDomain.CurrentDomain.BaseDirectory; } }
    static string FormatBytes(long n) {return n >= 1073741824 ? (n/1073741824.0).ToString("0.00")+" GiB" : (n/1048576.0).ToString("0.0")+" MiB";}
    static long Bytes(XElement x) {return (long)x.Attribute("bytes");}
    static string NameOf(XElement x) {return (string)x.Attribute("name");}
    static string Id(XElement x) {return (string)x.Attribute("id");}
    static bool Required(XElement o){return Id(o)=="core" || Id(o)=="runtime";}
    [System.Runtime.InteropServices.DllImport("kernel32.dll")]
    static extern bool GlobalMemoryStatusEx(ref Memory info);
    [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
    struct Memory {
        public uint length,load;
        public ulong total,available,page,pageFree,virtualSize,virtualFree,extended;
    }
    static readonly string[] tiers={"Low","Balanced","High","Ultra"};
    // Match GPU::init's desktop high-performance preference, even on
    // hybrid laptops. The XR runtime can still select another adapter.
    [DllImport("dxgi.dll")]
    static extern int CreateDXGIFactory2(uint flags,ref Guid iid,out IntPtr factory);
    [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]
    struct AdapterInfo {
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=128)] public string name;
        public uint vendor,device,subsys,revision;
        public UIntPtr local,system,shared;
        public long luid;
        public uint flags;
    }
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    delegate int Enumerate(IntPtr self,uint index,uint preference,ref Guid iid,out IntPtr adapter);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    delegate int Describe(IntPtr self,out AdapterInfo info);
    static Delegate Method(IntPtr self,int slot,Type type){
        return Marshal.GetDelegateForFunctionPointer(Marshal.ReadIntPtr(Marshal.ReadIntPtr(self),slot*IntPtr.Size),type);
    }
    static ulong Graphics(out string name){
        name="unknown GPU";
        IntPtr f=IntPtr.Zero,a=IntPtr.Zero;
        try{
            Guid factory=new Guid("c1b6694f-ff09-44a9-b03c-77900a0a1d17");
            Guid adapter=new Guid("29038f61-3839-4626-91fd-086879011a05");
            if(CreateDXGIFactory2(0,ref factory,out f)<0)return 0;
            if(((Enumerate)Method(f,29,typeof(Enumerate)))(f,0,2,ref adapter,out a)<0)return 0;
            AdapterInfo info;
            if(((Describe)Method(a,10,typeof(Describe)))(a,out info)<0 || (info.flags&2)!=0)return 0;
            name=info.name;
            return info.local.ToUInt64()>>20;
        }catch(DllNotFoundException){}catch(EntryPointNotFoundException){}catch(COMException){}
        finally{if(a!=IntPtr.Zero)Marshal.Release(a);if(f!=IntPtr.Zero)Marshal.Release(f);}
        return 0;
    }
    static int Tier(ulong video,ulong ram,int cpu,out int imagery){
        imagery=video>=12000 && ram>=15000?3:video>=8000 && ram>=15000?2:video>=4000 && ram>=7600?1:0;
        return Math.Min(imagery,ram>=31000 && cpu>=12?3:ram>=15000 && cpu>=8?2:cpu>=4?1:0);
    }
    static int Hardware(out string summary,out int imagery){
        var memory=new Memory{length=(uint)Marshal.SizeOf(typeof(Memory))};
        ulong ram=GlobalMemoryStatusEx(ref memory)?memory.total>>20:0;
        string name;
        ulong video=Graphics(out name);
        int cpu=Environment.ProcessorCount;
        int tier=Tier(video,ram,cpu,out imagery);
        summary=name+", "+cpu+" threads, "+ram+" MiB RAM, "+video+" MiB VRAM, imagery "+tiers[imagery];
        return tier;
    }
    static int Hardware(out string summary){
        int imagery;
        return Hardware(out summary,out imagery);
    }
    static void Seed(string root,bool reassess=false){
        string file=Safe(root,"initial-graphics.txt");
        if(File.Exists(file)&&!reassess)return;
        string summary;
        int imagery;
        int level=Hardware(out summary,out imagery);
        using(var output=new StreamWriter(new FileStream(file,reassess?FileMode.Create:FileMode.CreateNew,FileAccess.Write))){
            WriteProfile(output,level,imagery);
        }
    }
    static void WriteProfile(TextWriter output,int level,int imagery){
        output.WriteLine(level);
        output.WriteLine("EARTH1 "+imagery+" "+Math.Max(0,level-1));
    }
    static string Group(XElement x) {return (string)x.Attribute("group");}
    static string Hash(string file) {
        using(var h=new SHA256Cng())using(var f=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read,1048576,FileOptions.SequentialScan))
            return BitConverter.ToString(h.ComputeHash(f)).Replace("-","").ToLowerInvariant();
    }
    static bool Valid(string path,XElement file) {
        return File.Exists(path) && new FileInfo(path).Length==Bytes(file) && Hash(path)==(string)file.Attribute("sha");
    }
    static bool Previous(string path,XElement file) {
        string previous=(string)file.Attribute("previous");
        if(previous==null || !File.Exists(path))return false;
        string actual=Hash(path);
        return previous.Split(',').Contains(actual);
    }
    static XElement[] SelectParts(IEnumerable<string> ids) {
        var wanted=new HashSet<string>(ids);
        wanted.Add("core");wanted.Add("runtime");
        // Resolve the catalog's optional prerequisites before choosing scenario packs.
        var queue=new Queue<string>(wanted);
        while(queue.Count>0){
            string id=queue.Dequeue();
            var option=options.FirstOrDefault(o=>Id(o)==id);
            if(option==null)throw new Exception("Unknown selection: "+id);
            string required=(string)option.Attribute("requires");
            if(!String.IsNullOrEmpty(required))
                foreach(string dependency in required.Split(','))
                    if(wanted.Add(dependency))queue.Enqueue(dependency);
        }
        if(wanted.Contains("venus") || wanted.Contains("mercury"))wanted.Add("solar-terrain");
        if(wanted.Contains("solar-terrain"))wanted.Add("orbit");
        if(wanted.Any(id=>!options.Any(o=>Id(o)==id)))throw new Exception("Unknown selection");
        return parts.Where(p=>wanted.Contains(Group(p)) ||
            (Group(p).StartsWith("auto:") && Group(p).Substring(5).Split(',').All(wanted.Contains))).ToArray();
    }
    static string Safe(string root,string relative) {
        if(Path.IsPathRooted(relative)||relative.Contains(":")||relative.Split('/','\\').Any(s=>s==".."||s=="."||s==""))
            throw new IOException("Invalid catalog path");
        string path=Path.GetFullPath(Path.Combine(root,relative));
        if(!path.StartsWith(root,StringComparison.OrdinalIgnoreCase))throw new IOException("Outside installation");
        for(string p=path;p!=null;p=Path.GetDirectoryName(p))
            if((Directory.Exists(p)||File.Exists(p))&&(File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Choose a folder without junctions or links: "+p);
        return path;
    }
    static string Obtain(string source,string cache,XElement p,Action<string> report) {
        string name=NameOf(p);
        if(source.TrimEnd('/')==(string)catalog.Attribute("source") && p.Attribute("source")!=null)
            source=(string)p.Attribute("source");
        if(Directory.Exists(source)){
            string local=Path.Combine(source,name);
            if(!Valid(local,p))throw new IOException("Missing or damaged pack: "+name);
            return local;
        }
        Uri uri;
        if(!Uri.TryCreate(source.TrimEnd('/')+"/",UriKind.Absolute,out uri)||uri.Scheme!="https"||uri.Query!=""||uri.Fragment!="")
            throw new IOException("Enter a local pack folder or HTTPS release directory.");
        Directory.CreateDirectory(cache);
        string partial=Safe(cache,name+".partial");
        if(Valid(partial,p))return partial;
        for(int attempt=1;attempt<=3;attempt++){
            try {
                long offset=File.Exists(partial)?new FileInfo(partial).Length:0;
                if(offset>=Bytes(p))offset=0;
                var req=(HttpWebRequest)WebRequest.Create(new Uri(uri,name));
                req.UserAgent="Sim2027-Setup/1";
                req.Timeout=30000;req.ReadWriteTimeout=30000;
                if(offset>0)req.AddRange(offset);
                using(var resp=(HttpWebResponse)req.GetResponse()){
                    if(resp.ResponseUri.Scheme!="https")throw new IOException("HTTPS required");
                    if(resp.StatusCode==HttpStatusCode.OK)offset=0;
                    else if(resp.StatusCode!=HttpStatusCode.PartialContent ||
                        !(resp.Headers["Content-Range"]??"").StartsWith("bytes "+offset+"-"))throw new IOException("Unexpected download range");
                    using(var input=resp.GetResponseStream())
                    using(var output=new FileStream(partial,offset>0?FileMode.Append:FileMode.Create,FileAccess.Write,FileShare.None)){
                        byte[] buffer=new byte[131072];int n;
                        long next=offset;
                        while((n=input.Read(buffer,0,buffer.Length))>0){
                            if(output.Length+n>Bytes(p))throw new IOException("Pack exceeds catalog size");
                            output.Write(buffer,0,n);
                            if(output.Position>=next){report(name+"   "+FormatBytes(output.Position)+" / "+FormatBytes(Bytes(p)));next=output.Position+4194304;}
                        }
                    }
                }
                if(Valid(partial,p))return partial;
                if(new FileInfo(partial).Length==Bytes(p))File.Delete(partial);
                throw new IOException("Incomplete or damaged download: "+name);
            } catch(Exception e) {
                if(attempt==3)throw;
                report("Retrying "+name+"   "+e.Message);
                System.Threading.Thread.Sleep(1000*attempt);
            }
        }
        throw new IOException(name);
    }
    static void Install(string source,string destination,XElement[] selected,Action<string> report) {
        string root=Path.GetFullPath(destination).TrimEnd('\\')+"\\";
        if(root==Path.GetPathRoot(root)||Directory.Exists(Path.Combine(root,".git")))throw new IOException("Choose a dedicated Sim2027 folder outside a source repository.");
        string cache=Safe(root,".sim2027-downloads")+"\\";
        var todo=new List<XElement>();
        var missing=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        long space=0;
        foreach(var p in selected){
            report("Checking "+NameOf(p));
            foreach(var f in p.Elements()){
                string path=Safe(root,NameOf(f));
                if(File.Exists(path)){
                    if(!Valid(path,f)){
                        if(!Previous(path,f))throw new IOException("Existing file differs. Preserved it. Choose an empty folder or back up and move this file first:\n"+path);
                        missing.Add(path); space+=Bytes(f);
                    }
                }else{missing.Add(path);space+=Bytes(f);}
            }
            if(p.Elements().Any(f=>missing.Contains(Path.GetFullPath(Path.Combine(root,NameOf(f))))))todo.Add(p);
        }
        if(todo.Count==0){Seed(root);report("All selected files verified.");return;}
        bool remote=!Directory.Exists(source);
        if(remote)space+=todo.Max(y=>Bytes(y));
        if(new DriveInfo(Path.GetPathRoot(root)).AvailableFreeSpace<space+67108864)throw new IOException("Insufficient free space. Allow "+FormatBytes(space+67108864));
        Directory.CreateDirectory(root);
        int index=0;
        foreach(var p in todo){
            report("Pack "+(++index)+" of "+todo.Count+"   "+NameOf(p));
            string zip=Obtain(source,cache,p,report);
            using(var stream=File.OpenRead(zip))
            using(var archive=new ZipArchive(stream,ZipArchiveMode.Read)){
                foreach(var f in p.Elements()){
                    string path=Safe(root,NameOf(f));
                    if(!missing.Contains(path))continue;
                    var entry=archive.GetEntry(NameOf(f));
                    if(entry==null||entry.Length!=Bytes(f))throw new IOException("Invalid archive entry: "+NameOf(f));
                    Directory.CreateDirectory(Path.GetDirectoryName(path));
                    string temp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
                    try{
                        using(var input=entry.Open())using(var output=File.Open(temp,FileMode.CreateNew,FileAccess.Write))
                            input.CopyTo(output);
                        if(!Valid(temp,f))throw new IOException("File verification failed: "+path);
                        if(Previous(path,f))
                            File.Replace(temp,path,path+".previous-"+Guid.NewGuid().ToString("N")+".bak");
                        else File.Move(temp,path);
                    }finally{if(File.Exists(temp))File.Delete(temp);}
                }
            }
            if(remote && zip.StartsWith(cache,StringComparison.OrdinalIgnoreCase))File.Delete(zip);
        }
        Seed(root);
        report("Installation complete. Open Run-Sim2027.cmd in the installation folder.");
    }
    CheckedListBox list=new CheckedListBox();
    TextBox source=new TextBox(),dest=new TextBox();
    Label total=new Label(),status=new Label();
    Button go=new Button();
    bool busy;
    T Place<T>(T c,int x,int y,int w,int h,string text) where T:Control {
        c.SetBounds(x,y,w,h); c.Text=text; Controls.Add(c);return c;
    }
    XElement[] Choice(){return SelectParts(list.CheckedIndices.Cast<int>().Select(i=>Id(options[i])));}
    void UpdateSize(){
        var p=Choice();
        total.Text=FormatBytes(p.Sum(y=>Bytes(y)))+" of packs    /    "+FormatBytes(p.SelectMany(x=>x.Elements()).Sum(y=>Bytes(y)))+" installed";
    }
    void Folder(TextBox box,int y,string path){
        Place(box,24,y,485,28,path);
        Place(new Button(),518,y-1,98,29,"Browse...").Click+=(s,e)=>{
            using(var d=new FolderBrowserDialog()){d.SelectedPath=box.Text;if(d.ShowDialog()==DialogResult.OK){
                    box.Text=d.SelectedPath;
#if CONTENT_MANAGER
                    if(box==dest)try{Populate();}catch(Exception ex){Problem(ex);}
#endif
                }}
        };
    }
    Setup(){
        Text="Sim2027  |  Content installer"; Font=new Font("Segoe UI",10); AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(640,656);FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;StartPosition=FormStartPosition.CenterScreen;
        Place(new Label(),24,15,590,40,"Sim2027    /    Choose content").Font=new Font("Segoe UI",17,FontStyle.Bold);
        Place(new Label(),24,58,590,24,"Pack folder or HTTPS release directory");Folder(source,83,(string)catalog.Attribute("source")??Local);
        Place(new Label(),24,119,590,24,"Install to a dedicated folder");Folder(dest,144,Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Sim2027-Preview"));
        Place(new Button(),24,185,144,32,"Earth starter").Click+=(s,e)=>Preset(false);
        Place(new Button(),179,185,144,32,"Full installation").Click+=(s,e)=>Preset(true);
        Place(new Label(),338,191,280,25,"Choose optional packs below.");
        Place(list,24,228,592,259,"");list.CheckOnClick=true;list.IntegralHeight=false;list.HorizontalScrollbar=true;
        foreach(var o in options){
            long n=parts.Where(p=>Group(p)==Id(o)).SelectMany(p=>p.Elements()).Sum(y=>Bytes(y));
            string title=(string)o.Attribute("title");
            if(Id(o).StartsWith("vehicle-"))title=((string)o.Attribute("category")??"Vehicle")+"  /  "+title;
            list.Items.Add(title+"    "+FormatBytes(n)+(Required(o)?"   (required)":""),Required(o));
        }
        list.ItemCheck+=(s,e)=>{
#if CONTENT_MANAGER
            if(loading)return;
#endif
            if(Required(options[e.Index]))e.NewValue=CheckState.Checked;BeginInvoke(new Action(UpdateSize));};
        Place(total,24,497,590,26,"");UpdateSize();
        Place(new Label(),24,525,592,26,"Close Sim2027 before installing. Unchecking a pack leaves it installed.");
        string summary;
        int tier=Hardware(out summary);
        Place(status,24,559,590,45,"New profiles start at "+tiers[tier]+"  /  "+summary);
        Place(go,414,604,202,38,"Install / verify").Click+=Run;
        FormClosing+=(s,e)=>{if(busy)e.Cancel=true;};
    }
    void Preset(bool full){for(int i=0;i<options.Length;i++)list.SetItemChecked(i,full||Required(options[i]));}
    async void Run(object sender,EventArgs args){
        var selection=Choice();string src=source.Text.Trim(),dir=dest.Text.Trim();
        if(src==""||dir==""){status.Text="Enter both paths.";return;}
#if CONTENT_MANAGER
        SetBusy(true);
        try{
            await Task.Run(()=>ManagedInstall(src,dir,selection,t=>Invoke(new Action(()=>status.Text=t))));
            Populate();status.Text="Verified. Open Run-Sim2027.cmd to play or Sim2027-Content.exe to manage content.";
        }catch(Exception e){Problem(e);}
        finally{SetBusy(false);}
#else
        busy=true;foreach(Control c in Controls)if(!(c is Label))c.Enabled=false;
        try{await Task.Run(()=>Install(src,dir,selection,t=>Invoke(new Action(()=>status.Text=t))));}
        catch(Exception e){status.Text="Stopped. Run again to continue.";MessageBox.Show(this,e.Message,Text);}
        finally{busy=false;foreach(Control c in Controls)c.Enabled=true;}
#endif
    }
    [STAThread] static int Main(string[] args){
        ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
#if CONTENT_MANAGER
        try{
            int result=ManagerMain(args);
            if(result>=0)return result;
        }catch(Exception ex){
            if(args.Length==0)MessageBox.Show(ex.Message,"Content Manager");
            else Console.Error.WriteLine(ex.Message);
            return 1;
        }
#endif
        if(args.Length>0){
            try{
                if(args[0]=="--reassess" && args.Length==2){Seed(args[1],true);return 0;}
                if(args[0]=="--profile-for" && args.Length==4){
                    int image,threads=int.Parse(args[3]);
                    if(threads<1)return 1;
                    int tier=Tier(ulong.Parse(args[1]),ulong.Parse(args[2]),threads,out image);
                    WriteProfile(Console.Out,tier,image);
                    return 0;
                }
                if(args[0]=="--profile-test"){
                    int image;
                    if(Tier(24576,65536,32,out image)!=3 || image!=3 ||
                       Tier(16384,16384,4,out image)!=1 || image!=3 ||
                       Tier(8192,16384,8,out image)!=2 || image!=2 ||
                       Tier(4096,16384,8,out image)!=1 || image!=1 ||
                       Tier(0,65536,32,out image)!=0 || image!=0)return 1;
                    return 0;
                }
                if(args[0]=="--hardware"){string info;int tier=Hardware(out info);Console.WriteLine(tiers[tier]+" / "+info);return 0;}
                if(args[0]=="--verify-packs"){foreach(var p in parts)if(!Valid(Path.Combine(Local,NameOf(p)),p))throw new IOException(NameOf(p));return 0;}
                if(args[0]=="--install" && args.Length>=3){
                    var selection=args.Skip(3).Contains("full")?parts:SelectParts(args.Skip(3));
#if CONTENT_MANAGER
                    ManagedInstall(args[1],args[2],selection,Console.WriteLine);
#else
                    Install(args[1],args[2],selection,Console.WriteLine);
#endif
                    return 0;
                }
                return 2;
            }catch(Exception e){Console.Error.WriteLine(e);return 1;}
        }
        Application.EnableVisualStyles();Application.Run(new Setup());return 0;
    }
}
