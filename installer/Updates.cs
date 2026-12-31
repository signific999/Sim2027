// Build with installer/build.ps1. The original bootstrap stays usable offline.
using System;
using System.IO;
using System.Net;
using System.Linq;
using System.Text;
using System.Drawing;
using System.Collections.Generic;
using System.Xml.Linq;
using System.Windows.Forms;
using System.Security.Cryptography;
using System.Reflection;
using System.Threading.Tasks;
using System.Diagnostics;

partial class Setup {
    const string Bootstrap = "Sim2027-Content.exe";
    const string Latest = "https://github.com/signific999/Sim2027-Content/releases/latest/download/Sim2027-Update.dat";
    static readonly XElement Trust = XElement.Load(Assembly.GetExecutingAssembly().GetManifestResourceStream("channel.xml"));
    static readonly long Built = (long)Trust.Attribute("sequence");
    static readonly int Version = (int)Trust.Attribute("manager");
    static bool Online { get { return Trust.Element("RSAKeyValue") != null; } }
    static readonly string Self = Assembly.GetExecutingAssembly().Location;
    static readonly string Home = Path.Combine(
#if MANAGER_TEST
        Environment.GetEnvironmentVariable("SIM2027_TEST_HOME") ?? Path.Combine(Local,"fixture"),
#else
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
#endif
        "Sim2027","channels",Digest(Trust.Element("RSAKeyValue")==null ? "offline" : Trust.Element("RSAKeyValue").ToString()));
    static readonly string Cached = Path.Combine(Home,"verified.dat");
    static readonly string Settings = Path.Combine(Home,"preferences.xml");
    static XElement preferences;
    static XElement release;
    static string warning = "";
    static long Sequence { get { return release==null ? Built : (long)release.Attribute("sequence"); } }
    static string Digest(string s){
        using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(Encoding.UTF8.GetBytes(s))).Replace("-","").ToLowerInvariant();
    }
    static void WriteAtomic(string file,byte[] bytes){
        Directory.CreateDirectory(Path.GetDirectoryName(file));
        string tmp=file+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllBytes(tmp,bytes);
            if(File.Exists(file)) File.Replace(tmp,file,null);
            else File.Move(tmp,file);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    static XElement ReadLocal(string path){
        return File.Exists(path)?XElement.Load(path):new XElement("state");
    }
    static bool PreferenceOn(string key){return (string)preferences.Attribute(key)!="off";}
    static void SavePrefs(){WriteAtomic(Settings,Encoding.UTF8.GetBytes(preferences.ToString()));}
    static byte[] Fetch(string url,int limit){
#if MANAGER_TEST
        string file=Path.Combine(Environment.GetEnvironmentVariable("SIM2027_TEST_HOME") ?? Path.Combine(Local,"fixture"),Path.GetFileName(url));
        if(new FileInfo(file).Length>limit)throw new IOException("Response too large");
        return File.ReadAllBytes(file);
#else
        var req=(HttpWebRequest)WebRequest.Create(url);
        req.Timeout=12000;req.ReadWriteTimeout=15000;req.UserAgent="Sim2027-Content/1";
        using(var res=(HttpWebResponse)req.GetResponse()){
            if(res.ResponseUri.Scheme!="https" || res.ContentLength>limit)throw new IOException("Invalid update response");
            using(var stream=res.GetResponseStream())using(var data=new MemoryStream()){
                var buf=new byte[65536];int n;
                while((n=stream.Read(buf,0,buf.Length))>0){
                    if(data.Length+n>limit)throw new IOException("Update too large");
                    data.Write(buf,0,n);
                }
                return data.ToArray();
            }
        }
#endif
    }
    static XElement Verify(byte[] envelope,bool enforceFloor=true){
        int split=Array.IndexOf(envelope,(byte)10);
        if(split<1 || split>2048)throw new InvalidDataException("Invalid signed update format");
        byte[] xml=envelope.Skip(split+1).ToArray();
        using(var rsa=new RSACryptoServiceProvider(new CspParameters(24){Flags=CspProviderFlags.CreateEphemeralKey})){
            rsa.FromXmlString(Trust.Element("RSAKeyValue").ToString());
            if(!rsa.VerifyData(xml,"SHA256",Convert.FromBase64String(Encoding.ASCII.GetString(envelope,0,split))))
                throw new InvalidDataException("Update signature check failed");
        }
        var next=XElement.Parse(Encoding.UTF8.GetString(xml));
        var map=next.Element("catalog");
        if(next.Name!="release" || map==null || (enforceFloor && ((long)next.Attribute("sequence")<Built ||
           (int)next.Attribute("manager")<Version)) || !map.Elements("option").Any(o=>Id(o)=="runtime") ||
           !map.Elements("part").Any() || !((string)map.Attribute("source")).StartsWith(
               "https://github.com/signific999/Sim2027-Content/releases/download/",StringComparison.Ordinal))
            throw new InvalidDataException("Incompatible or older update");
        return next;
    }
    static void Use(XElement next){
        release=next;
        catalog=next.Element("catalog");
        options=catalog.Elements("option").ToArray();parts=catalog.Elements("part").ToArray();
    }
    static void RefreshFeed(){
        var bytes=Fetch(Latest,8*1024*1024);
        var next=Verify(bytes);
        using(var gate=new System.Threading.Mutex(false,"Local\\Sim2027Feed-"+Digest(Home))){
            try{if(!gate.WaitOne(5000))throw new IOException("Another check is running");}
            catch(System.Threading.AbandonedMutexException){}
            try{
                if(File.Exists(Cached)){
                    var prev=Verify(File.ReadAllBytes(Cached),false);
                    if((long)next.Attribute("sequence")<(long)prev.Attribute("sequence") ||
                        (int)next.Attribute("manager")<(int)prev.Attribute("manager") ||
                        ((long)next.Attribute("sequence")== (long)prev.Attribute("sequence") && !XNode.DeepEquals(next,prev)))
                        throw new InvalidDataException("Rejected an older or conflicting release");
                }
                WriteAtomic(Cached,bytes);Use(next);
            }finally{gate.ReleaseMutex();}
        }
    }
    static bool NeedsManager {get{return release!=null && (int)release.Attribute("manager")>Version;}}
    static string CurrentManager(bool download){
        if(!NeedsManager)return null;
        string hash=(string)release.Attribute("sha");
        if(hash==null || hash.Length!=64 || !hash.All(Uri.IsHexDigit))throw new InvalidDataException("Invalid manager hash");
        string path=Path.Combine(Home,"manager-"+hash+".exe");
        if(!File.Exists(path) || Hash(path)!=hash){
            if(!download)return null;
            var bytes=Fetch((string)catalog.Attribute("source")+"/Sim2027-Setup.exe",32*1024*1024);
            using(var h=SHA256.Create())
                if(BitConverter.ToString(h.ComputeHash(bytes)).Replace("-","").ToLowerInvariant()!=hash)
                    throw new InvalidDataException("Manager verification failed");
            WriteAtomic(path,bytes);
        }
        if(Hash(path)!=hash)throw new InvalidDataException("Manager changed on disk");
        return path;
    }
    static string Receipt(string dir){
        string root=Path.GetFullPath(dir).TrimEnd('\\')+"\\";
        return Safe(root,".sim2027-content/installed.xml");
    }
    static string Fingerprint(IEnumerable<XElement> groups){
        return Digest(String.Join("\n",groups.SelectMany(p=>p.Elements("file"))
            .Select(f=>NameOf(f)+" "+(string)f.Attribute("sha")).OrderBy(n=>n,StringComparer.Ordinal)));
    }
    static Dictionary<string,string> Inventory(string dir){
        var result=new Dictionary<string,string>();
        var saved=ReadLocal(Receipt(dir));
        foreach(var o in options){
            string id=Id(o);
            var group=parts.Where(p=>Group(p)==id).ToArray();
            var files=group.SelectMany(p=>p.Elements("file")).ToArray();
            var found=saved.Elements("installed").FirstOrDefault(x=>Id(x)==id);
            int present=files.Count(f=>File.Exists(Path.Combine(dir,NameOf(f))));
            bool fresh=saved.HasElements && !saved.Elements("seen").Any(x=>Id(x)==id);
            if(found==null && (present==0 || (fresh && !Required(o)))) result[id]=fresh?"New":"Not installed";
            else if(found==null)result[id]="Verify existing";
            else if((string)found.Attribute("sha")!=Fingerprint(group))result[id]="Update available";
            else if(present!=files.Length || files.Any(f=>new FileInfo(Path.Combine(dir,NameOf(f))).Length!=Bytes(f)))
                result[id]="Repair needed";
            else result[id]="Current";
        }
        return result;
    }
    static void Record(string dir,XElement[] selected){
        string path=Receipt(dir);
        var data=ReadLocal(path);
        data.SetAttributeValue("sequence",Sequence);
        data.Elements("seen").Remove();
        foreach(var o in options){
            string id=Id(o);
            data.Add(new XElement("seen",new XAttribute("id",id)));
            var group=selected.Where(p=>Group(p)==id).ToArray();
            if(group.Length==0)continue;
            data.Elements("installed").Where(x=>Id(x)==id).Remove();
            data.Add(new XElement("installed",new XAttribute("id",id),new XAttribute("sha",Fingerprint(group))));
        }
        foreach(var p in selected.Where(p=>Group(p).StartsWith("auto:")).GroupBy(Group)){
            data.Elements("scenario").Where(x=>Id(x)==p.Key).Remove();
            data.Add(new XElement("scenario",new XAttribute("id",p.Key),new XAttribute("sha",Fingerprint(p))));
        }
        string bootstrap=Safe(Path.GetFullPath(dir).TrimEnd('\\')+"\\",Bootstrap);
        if(!File.Exists(bootstrap)){
            WriteAtomic(bootstrap,File.ReadAllBytes(Self));
            data.SetAttributeValue("bootstrap",Hash(Self));
        }else if(!String.Equals(Self,bootstrap,StringComparison.OrdinalIgnoreCase)
                 && (string)data.Attribute("bootstrap")==Hash(bootstrap)
                 && Version>((int?)data.Attribute("manager")??0)){
            // A manually downloaded installer can also advance a recognized bootstrap.
            WriteAtomic(bootstrap,File.ReadAllBytes(Self));
            data.SetAttributeValue("bootstrap",Hash(Self));
        }
        data.SetAttributeValue("manager",Version);
        WriteAtomic(path,Encoding.UTF8.GetBytes(data.ToString()));
    }
    static bool ScenarioUpdates(string dir){
        var data=ReadLocal(Receipt(dir));
        return SelectParts(data.Elements("installed").Select(Id).Where(id=>options.Any(o=>Id(o)==id)))
            .Where(p=>Group(p).StartsWith("auto:")).GroupBy(Group)
            .Any(g=>!data.Elements("scenario").Any(x=>Id(x)==g.Key && (string)x.Attribute("sha")==Fingerprint(g)));
    }
    static void ManagedInstall(string src,string dir,XElement[] selected,Action<string> report){
        if(NeedsManager)throw new IOException("Update the Content Manager first.");
        if(Online && File.Exists(Cached) && (long)Verify(File.ReadAllBytes(Cached),false).Attribute("sequence")>Sequence)
            throw new IOException("A newer catalog was downloaded. Reopen the manager before installing.");
        using(var gate=new System.Threading.Mutex(false,"Local\\Sim2027Install-"+Digest(Path.GetFullPath(dir).TrimEnd('\\').ToLowerInvariant()))){
            try{if(!gate.WaitOne(0))throw new IOException("This installation is already being updated.");}
            catch(System.Threading.AbandonedMutexException){}
            try{
                if(((long?)ReadLocal(Receipt(dir)).Attribute("sequence")??0)>Sequence)
                    throw new IOException("This installation needs a newer catalog. Check for updates.");
                string binary=Path.Combine(dir,"build","Release","Sim2027.exe");
                string bootstrap=Safe(Path.GetFullPath(dir).TrimEnd('\\')+"\\",Bootstrap);
                if(File.Exists(bootstrap) && !String.Equals(Self,bootstrap,StringComparison.OrdinalIgnoreCase)
                   && (string)ReadLocal(Receipt(dir)).Attribute("bootstrap")!=Hash(bootstrap))
                    throw new IOException("Unrecognized existing manager. Preserved "+bootstrap);
                if(File.Exists(binary)){
                    using(File.Open(binary,FileMode.Open,FileAccess.Read,FileShare.None)){}
                }
                Install(src,dir,selected,report);
                Record(dir,selected);
            }finally{gate.ReleaseMutex();}
        }
    }

    static string StartFolder(){
        return Path.GetFileName(Self).Equals(Bootstrap,StringComparison.OrdinalIgnoreCase)
            ? Local.TrimEnd('\\') : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Sim2027-Preview");
    }
    static bool Handoff(string folder,bool notify,bool download){
        string exe=CurrentManager(download);
        if(exe==null)return false;
        string full=Path.GetFullPath(folder).TrimEnd('\\');
        if(full.Contains("\""))throw new IOException("Invalid folder");
        Process.Start(new ProcessStartInfo(exe,(notify?"--remind ":"--open ")+"\""+full+"\""){UseShellExecute=false,WorkingDirectory=Home});
        return true;
    }
    static int ManagerMain(string[] args){
        if(args.Length==2 && args[0]=="--verify-feed"){
            if(!Online)throw new IOException("No update signing key.");
            var signed=Verify(File.ReadAllBytes(args[1]));
            if((long)signed.Attribute("sequence")!=Built || (int)signed.Attribute("manager")!=Version ||
               (string)signed.Attribute("sha")!=Hash(Path.Combine(Local,"Sim2027-Setup.exe")) ||
               !XNode.DeepEquals(signed.Element("catalog"),catalog))
                throw new InvalidDataException("Signed release does not match this installer.");
            Console.WriteLine("Verified catalog and GUI installer for release "+Built);
            return 0;
        }
        preferences=ReadLocal(Settings);
        string mode=args.FirstOrDefault()??"";
        bool notify=mode=="--notify" || mode=="--remind";
        bool check=mode=="--check" && args.Length==2;
        bool gui=mode=="--offline" || mode=="" || mode=="--open" || mode=="--remind" || mode=="--notify";
        string folder=(mode=="--open" || mode=="--remind" || check)?args[1]:StartFolder();
        if(mode=="--notify"){
            if(!Online || !PreferenceOn("checks"))return 0;
            string stamp=Path.Combine(Home,"last-"+Digest(folder));
            if(File.Exists(stamp) && File.GetLastWriteTimeUtc(stamp)>DateTime.UtcNow.AddHours(-24))return 0;
        }
        if(Online && File.Exists(Cached)){
            try{
                byte[] saved=File.ReadAllBytes(Cached);
                var prior=Verify(saved,false);
                if((long)prior.Attribute("sequence")>=Built && (int)prior.Attribute("manager")>=Version)Use(prior);
            }catch(Exception e){warning=e.Message;}
        }
        if(check && !Online)throw new IOException("This build has no configured signing key.");
        if(Online && (check || ((mode=="" || mode=="--notify") && PreferenceOn("checks")))){
            try{
                RefreshFeed();warning="";
                if(mode=="--notify")WriteAtomic(Path.Combine(Home,"last-"+Digest(folder)),new byte[0]);
            }catch(Exception e){
                if(check)throw;
                warning="Offline or update rejected. Using last trusted catalog. "+e.Message;
            }
        }
#if MANAGER_TEST
        if(mode=="--test-ui"){
            Application.EnableVisualStyles();
            using(var form=new Setup(args[1])){
                form.CreateControl();
                using(var bmp=new Bitmap(form.Width,form.Height)){
                    form.DrawToBitmap(bmp,new Rectangle(0,0,bmp.Width,bmp.Height));
                    bmp.Save(args[2],System.Drawing.Imaging.ImageFormat.Png);
                }
                if(form.list.Items.Count!=options.Length || !form.list.CheckedIndices.Cast<int>().Any())return 1;
                form.checks.Checked=false;form.automatic.Checked=false;form.alerts.Checked=false;
                var persisted=ReadLocal(Settings);
                return new[]{"checks","manager","notify"}.All(k=>(string)persisted.Attribute(k)=="off")?0:1;
            }
        }
        if(mode=="--test-manager"){
            RefreshFeed();
            Console.WriteLine(CurrentManager(true)??"current");
            return 0;
        }
        if(mode=="--test-version"){Console.WriteLine(Version);return 0;}
        if(mode=="--test-prompt"){
            preferences.SetAttributeValue("checks","on");
            preferences.SetAttributeValue("manager","on");
            preferences.SetAttributeValue("notify","off");
            SavePrefs();
            return 0;
        }
#endif
        if(check){
            Console.WriteLine("Catalog "+Sequence+(NeedsManager?" / Content Manager update available":""));
            foreach(var pair in Inventory(folder))Console.WriteLine(pair.Key+"  "+pair.Value);
            if(ScenarioUpdates(folder))Console.WriteLine("Scenario updates available");
            return 0;
        }
        if(!gui)return -1;
        Application.EnableVisualStyles();
        if(NeedsManager){
            try{if(Handoff(folder,notify,mode!="--offline" && PreferenceOn("manager")))return 0;}
            catch(Exception e){warning="Manager update failed. "+e.Message;}
        }
        if(notify){
#if MANAGER_TEST
            File.WriteAllText(Path.Combine(Environment.GetEnvironmentVariable("SIM2027_TEST_HOME"),"handoff.txt"),Version.ToString());
#endif
            if(!PreferenceOn("notify"))return 0;
            var changes=Inventory(folder).Where(p=>p.Value=="New" || p.Value=="Update available" || p.Value=="Repair needed")
                .Select(p=>p.Value+" - "+(string)options.First(o=>Id(o)==p.Key).Attribute("title")).ToList();
            if(ScenarioUpdates(folder))changes.Add("New or updated scenarios");
            if(NeedsManager)changes.Add("Content Manager update available");
            if(changes.Count==0)return 0;
            string summary=String.Join("\n",changes.Take(8))+(changes.Count>8?"\nMore updates in Content Manager":"");
            if(MessageBox.Show(summary+"\n\nOpen Content Manager? Close the simulator before installing.",
                    "Sim2027 updates",MessageBoxButtons.YesNo,MessageBoxIcon.Information)!=DialogResult.Yes)return 0;
        }
        Application.Run(new Setup(folder));return 0;
    }

    Button refresh=new Button(),upgrade=new Button();
    CheckBox checks=new CheckBox(),alerts=new CheckBox(),automatic=new CheckBox();
    bool loading;
    void Populate(){
        loading=true;
        try{
            var states=Inventory(dest.Text);
            list.Items.Clear();
            foreach(var o in options){
                string id=Id(o),state=states[id];
                string title=(string)o.Attribute("title");
                if(o.Attribute("category")!=null)title=(string)o.Attribute("category")+" / "+title;
                long n=parts.Where(p=>Group(p)==id).Sum(p=>Bytes(p));
                list.Items.Add(state+"   |   "+title+"   "+FormatBytes(n)+(Required(o)?"  (required)":""),
                    Required(o) || (state!="New" && state!="Not installed"));
            }
            UpdateSize();
            status.Text=(warning!=""?warning:"Catalog "+Sequence+(Online?"  /  Signed channel":"  /  Offline build")+
                (ScenarioUpdates(dest.Text)?"  /  Scenario updates available":""))+
                (NeedsManager?"  /  Manager update required":"");
        }finally{loading=false;}
    }
    void SetBusy(bool value){
        busy=value;
        foreach(Control c in Controls)if(!(c is Label))c.Enabled=!value;
        if(!value){
            upgrade.Enabled=NeedsManager;
            go.Enabled=!NeedsManager;
            checks.Enabled=alerts.Enabled=automatic.Enabled=refresh.Enabled=Online;
        }
    }
    void Preference(CheckBox box,int x,int w,string key,string label){
        Place(box,x,566,w,28,label);
        box.Checked=Online && PreferenceOn(key);
        box.CheckedChanged+=(s,e)=>{
            preferences.SetAttributeValue(key,box.Checked?"on":"off");
            try{SavePrefs();}catch(Exception ex){MessageBox.Show(this,ex.Message,Text);}
        };
    }
    void Problem(Exception ex){status.Text="Stopped. "+ex.Message;MessageBox.Show(this,ex.Message,Text);}
    Setup(string folder):this(){
        Text="Sim2027 Content Manager";
        dest.Text=folder;
        ClientSize=new Size(640,730);
        Preference(checks,24,180,"checks","Check automatically");
        Preference(alerts,210,160,"notify","Notify at launch");
        Preference(automatic,373,251,"manager","Auto-update manager");
        status.SetBounds(24,601,592,56);
        go.SetBounds(414,668,202,38);
        Place(refresh,24,668,177,38,"Check for updates").Click+=async (s,e)=>{
            SetBusy(true);status.Text="Checking for signed updates...";
            try{
                string previous=(string)catalog.Attribute("source");
                await Task.Run(()=>RefreshFeed());warning="";
                if(source.Text==previous)source.Text=(string)catalog.Attribute("source");
                Populate();
                if(NeedsManager && PreferenceOn("manager"))await Upgrade();
            }catch(Exception ex){Problem(ex);}
            finally{SetBusy(false);}
        };
        Place(upgrade,211,668,192,38,"Update manager").Click+=async (s,e)=>{
            SetBusy(true);
            try{await Upgrade();}catch(Exception ex){Problem(ex);}finally{SetBusy(false);}
        };
        dest.Leave+=(s,e)=>{if(!busy && dest.Text.Trim()!="")try{Populate();}catch(Exception ex){Problem(ex);}};
        try{Populate();}catch(Exception ex){Problem(ex);}
        SetBusy(false);
    }
    async Task Upgrade(){
        string folder=dest.Text;
        if(await Task.Run(()=>Handoff(folder,false,true))){
            busy=false;Close();
        }
    }
}
