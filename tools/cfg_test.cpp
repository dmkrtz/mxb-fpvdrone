// Offline check of the settings migration (cfg.h) and the state model (state.h): no game, no Windows.   sh tools/cfg_test.sh
#include <cstring>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <map>
#include "../cfg.h"
#include "../state.h"
namespace fs=std::filesystem;
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string ser(const cfg::Doc& d){std::string s;for(auto& l:d.lines)s+=l.raw+"\n";return s;}
static std::string readAll(const fs::path& p){std::ifstream f(p,std::ios::binary);std::stringstream s;s<<f.rdbuf();return s.str();}
static void writeAll(const fs::path& p,const std::string& t){std::ofstream f(p,std::ios::binary);f<<t;}
// a settings file as 1.3.2 writes it (all keys of save())
static std::string v132(int cinema,int fmode,int custom){
    std::string s="preset=1\nsound_on=1\nsound_vol=0.35\nfmode="+std::to_string(fmode)+"\nthr_in=2\nlayout=1\ninv_pitch=0\nair_mode=1\nalt_hold=0\nturtle=0\nosd=1\npilot=5\nd_frame=3\nd_accent=2\nd_props=0\nd_tpu=0\nd_ant=2\nd_cam=1\n";
    const char* ps[]={"dist=1","height=1.25","chase=3.4","accel=10.5","maxspeed=75","manual=18","boost=45","crate=200","rate=670","uptilt=25","pan=0","atilt=35","tdh=8","landh=0"};
    for(auto p:ps)s+=std::string(p)+"\n";s+="cinema="+std::to_string(cinema)+"\nonline=0\ninfo_seen=131\nc_have="+std::to_string(custom)+"\nc_on="+std::to_string(custom)+"\nc_fmode=1\nc_alt=0\nc_air=1\nc_uptilt=25\n";
    return s;}
static const std::string V4=std::to_string(cfg::VERSION);
static std::map<std::string,std::string> kv(const cfg::Doc& d){std::map<std::string,std::string> m;for(auto& l:d.lines)m[l.key]=l.val;return m;}

int main(){
    // --- migration of 1.3.2 files: every old value survives, new keys appear, cinema decides cc_manual
    for(int cin=0;cin<2;cin++)for(int fm=0;fm<5;fm++)for(int cu=0;cu<2;cu++){
        std::string text=v132(cin,fm,cu);auto d=cfg::parse(text);auto before=kv(d);
        CHECK(cfg::version(d)==0);
        auto r=cfg::migrate(d,true);CHECK(r.migrated&&r.from==0&&!r.fresh);
        auto after=kv(d);
        for(auto& e:before)CHECK(after[e.first]==e.second);                       // nothing changed or lost
        CHECK(after["cfg_ver"]==V4);CHECK(after["ctrl_scheme"]=="0"&&after["tl_track_manual"]=="1"&&after["tl_track_auto"]=="0"&&after["tl_move"]=="0"&&after["follow_style"]=="0");CHECK(after["cc_manual"]==(cin?"1":"0"));CHECK(after["cc_auto"]=="2");CHECK(after["body_heading"]=="0");
        CHECK(after["return_manual"]=="0"&&after["return_auto"]=="1"&&after["action_gimbal"]=="0"&&after["key_menu"]=="0");
        // repeat: a second migration (second start) changes nothing
        std::string once=ser(d);auto r2=cfg::migrate(d,true);CHECK(!r2.migrated&&r2.from==cfg::VERSION);CHECK(ser(d)==once);
        // and parsing the written text again gives the same document
        auto d2=cfg::parse(once);CHECK(ser(d2)==once);auto r3=cfg::migrate(d2,true);CHECK(!r3.migrated&&ser(d2)==once);}
    // --- values the file already has are never overwritten by the migration
    {auto d=cfg::parse(v132(1,1,1)+"cc_manual=2\nreturn_manual=2\nreturn_speed=120\n");cfg::migrate(d,true);auto m=kv(d);
     CHECK(m["cc_manual"]=="2"&&m["return_manual"]=="2"&&m["return_speed"]=="120");}
    // --- missing / empty / incomplete / invalid files
    {cfg::Doc d;auto r=cfg::migrate(d,false);CHECK(r.fresh&&!r.migrated&&d.lines.empty());}                // no file
    {auto d=cfg::parse("");auto r=cfg::migrate(d,true);CHECK(r.fresh&&!r.migrated);}                         // empty file
    {auto d=cfg::parse("fmode=1\n");auto r=cfg::migrate(d,true);CHECK(r.migrated);auto m=kv(d);CHECK(m["fmode"]=="1"&&m["cfg_ver"]==V4&&m["cc_manual"]=="0");}   // incomplete
    {std::string junk;for(int i=0;i<3000;i++)junk+=char(i*7+13);auto d=cfg::parse(junk);auto r=cfg::migrate(d,true);
     CHECK(r.fresh||r.migrated);for(auto& l:d.lines)CHECK(l.key.size()<=63);}                                // binary garbage: no crash, no huge keys
    {auto d=cfg::parse("fmode=abc\nlayout=\nsound_vol=nan\nrate=inf\n=5\nnoequals\n# comment\n;x=1\r\ncfg_ver=zzz\nosd=1\r\n");
     auto m=kv(d);CHECK(m.count("osd")&&!m.count("noequals")&&!m.count("")&&!m.count("# comment"));
     float f;CHECK(!cfg::number(m["fmode"],f));CHECK(!cfg::number(m["layout"],f));CHECK(!cfg::number(m["sound_vol"],f));CHECK(!cfg::number(m["rate"],f));
     CHECK(cfg::version(d)==0);CHECK(cfg::number("1.5abc",f)&&f==1.5f);}                                       // (numeric prefix as with sscanf in 1.3.2)
    {auto d=cfg::parse("cfg_ver=4\nfmode=1\n");auto before=ser(d);auto r=cfg::migrate(d,true);CHECK(!r.migrated&&ser(d)==before);}   // already current
    {auto d=cfg::parse("cfg_ver=9\nfmode=1\n");auto before=ser(d);auto r=cfg::migrate(d,true);CHECK(!r.migrated&&r.future&&ser(d)==before);}   // newer format: untouched, flagged so nothing is written back
    {auto d=cfg::parse("cfg_ver=-1\nfmode=1\n");CHECK(cfg::version(d)==0);}
    // --- unknown keys survive (downgrade / upgrade round trip), duplicates collapse
    {auto d=cfg::parse(v132(0,1,0)+"future_key=3\nfuture_key=4\nquick_menu_theme=dark\n");cfg::migrate(d,true);
     auto known=[](const char* k){return !strncmp(k,"future",6)?false:!strcmp(k,"quick_menu_theme")?false:true;};
     auto u=cfg::unknown(d,known);CHECK(u.size()==2&&u[0]=="future_key=4"&&u[1]=="quick_menu_theme=dark");}
    // --- backup: created once, never overwritten, original untouched
    {fs::path dir=fs::temp_directory_path()/"cfgtest";fs::remove_all(dir);fs::create_directories(dir);auto f=dir/"fpvdrone_settings8.ini";
     writeAll(f,v132(1,2,1));std::string orig=readAll(f);
     CHECK(cfg::backupOnce(f,".bak_1_3_2"));CHECK(readAll(dir/"fpvdrone_settings8.ini.bak_1_3_2")==orig);
     writeAll(f,"changed\n");CHECK(cfg::backupOnce(f,".bak_1_3_2"));CHECK(readAll(dir/"fpvdrone_settings8.ini.bak_1_3_2")==orig);   // the first backup stays
     CHECK(!cfg::backupOnce(dir/"nofile.ini",".bak_1_3_2"));                                               // nothing to copy: reported
     // atomic write: replaces, no temp file left, an unwritable target leaves the old file
     CHECK(cfg::writeAtomic(f,"new\n"));CHECK(readAll(f)=="new\n");CHECK(!fs::exists(dir/"fpvdrone_settings8.ini.tmp"));
     CHECK(!cfg::writeAtomic(dir/"nodir"/"x.ini","a"));CHECK(readAll(f)=="new\n");
     // full cycle on disk: migrate, write, read, migrate again -> byte-identical
     writeAll(f,v132(1,1,1));auto d=cfg::parse(readAll(f));cfg::migrate(d,true);cfg::writeAtomic(f,ser(d));std::string s1=readAll(f);
     auto d2=cfg::parse(s1);auto r=cfg::migrate(d2,true);CHECK(!r.migrated);cfg::writeAtomic(f,ser(d2));CHECK(readAll(f)==s1);
     fs::remove_all(dir);}
    // --- backup that cannot be made (a folder is in the way): reported as failed, original untouched
    {fs::path dir=fs::temp_directory_path()/"cfgtest2";fs::remove_all(dir);fs::create_directories(dir);auto f=dir/"fpvdrone_settings8.ini";
     writeAll(f,v132(1,1,0));std::string orig=readAll(f);fs::create_directories(dir/"fpvdrone_settings8.ini.bak_1_3_2");
     CHECK(!cfg::backupOnce(f,".bak_1_3_2"));CHECK(readAll(f)==orig);fs::remove_all(dir);}
    // --- downgrade to 1.3.2 and upgrade again: 1.3.2 rewrites the file with its own keys only (no cfg_ver, no 1.4 keys, unknown keys gone)
    {auto d=cfg::parse(v132(1,2,1));cfg::migrate(d,true);cfg::set(d,"cc_manual","2");cfg::set(d,"return_speed","200");
     std::string v2=ser(d);CHECK(cfg::version(cfg::parse(v2))==cfg::VERSION);
     auto back=cfg::parse(v132(0,2,1));   // 1.3.2 saved the file again: cinema switched off meanwhile
     auto r=cfg::migrate(back,true);CHECK(r.migrated);auto m=kv(back);CHECK(m["cc_manual"]=="0"&&m["return_speed"]=="60"&&m["cinema"]=="0"&&m["cfg_ver"]==V4);}
    // --- alpha.5: a file of alpha.2 to alpha.4 (cfg_ver 2) gets the new keys with the defaults, everything else stays; explicit choices are never reset
    {std::string a4=v132(1,2,1)+"cfg_ver=2\ncc_manual=2\nreturn_manual=2\nreturn_speed=120\nhz_stab=70\nunknown_future=9\n";
     auto d=cfg::parse(a4);auto before=kv(d);auto r=cfg::migrate(d,true);CHECK(r.migrated&&r.from==2&&!r.future);auto m=kv(d);
     for(auto& e:before)if(e.first!="cfg_ver")CHECK(m[e.first]==e.second);                                  // nothing changed
     CHECK(m["cfg_ver"]==V4&&m["ctrl_scheme"]=="0"&&m["tl_track_manual"]=="1"&&m["follow_style"]=="0"&&m["unknown_future"]=="9");
     std::string once=ser(d);auto r2=cfg::migrate(d,true);CHECK(!r2.migrated&&ser(d)==once);}                // idempotent
    {auto d=cfg::parse("cfg_ver=2\nfmode=1\nctrl_scheme=1\ntl_track_manual=0\nfollow_style=1\n");cfg::migrate(d,true);auto m=kv(d);
     CHECK(m["ctrl_scheme"]=="1"&&m["tl_track_manual"]=="0"&&m["follow_style"]=="1"&&m["tl_move"]=="0");}  // the explicit scheme (Classic) survives the migration
    {auto d=cfg::parse("cfg_ver=4\nctrl_scheme=1\n");auto before=ser(d);cfg::migrate(d,true);CHECK(ser(d)==before);}   // a current file is never touched again
    // --- alpha.5e (cfg_ver 4): a file of alpha.5a-5c (cfg_ver 3) gets altitude control; the Dynamic follow style keeps its height behaviour, everything else stays
    {std::string a5=v132(1,2,1)+"cfg_ver=3\nctrl_scheme=1\nfollow_style=0\nfollow_style_extra=7\nchase=1\naccel=4\nmaxspeed=100\nunknown_future=9\n";
     auto d=cfg::parse(a5);auto before=kv(d);auto r=cfg::migrate(d,true);CHECK(r.migrated&&r.from==3&&!r.future);auto m=kv(d);
     for(auto& e:before)if(e.first!="cfg_ver")CHECK(m[e.first]==e.second);
     CHECK(m["cfg_ver"]==V4&&m["alt_ctrl"]=="1"&&m["ctrl_scheme"]=="1"&&m["chase"]=="1"&&m["accel"]=="4"&&m["unknown_future"]=="9");   // Terrain Follow: the tester's constant height
     std::string once=ser(d);auto r2=cfg::migrate(d,true);CHECK(!r2.migrated&&ser(d)==once);}
    {auto d=cfg::parse("cfg_ver=3\nfollow_style=1\n");cfg::migrate(d,true);CHECK(kv(d)["alt_ctrl"]=="2");}      // Dynamic style: the alpha.4 height behaviour stays
    {auto d=cfg::parse("cfg_ver=3\nfollow_style=1\nalt_ctrl=0\n");cfg::migrate(d,true);CHECK(kv(d)["alt_ctrl"]=="0");}   // an explicit choice is never replaced
    {auto d=cfg::parse("cfg_ver=2\nfollow_style=1\n");cfg::migrate(d,true);CHECK(kv(d)["alt_ctrl"]=="2");}
    {auto d=cfg::parse(v132(1,1,1));cfg::migrate(d,true);CHECK(kv(d)["alt_ctrl"]=="1");}                          // a 1.3.2 file: Consistent default, Terrain Follow
    {fs::path dir=fs::temp_directory_path()/"cfgtest5";fs::remove_all(dir);fs::create_directories(dir);auto f=dir/"fpvdrone_settings8.ini";
     writeAll(f,"cfg_ver=3\nfmode=2\n");std::string orig=readAll(f);CHECK(cfg::backupOnce(f,".bak_alpha5"));writeAll(f,"cfg_ver=4\nfmode=3\n");
     CHECK(cfg::backupOnce(f,".bak_alpha5")&&readAll(dir/"fpvdrone_settings8.ini.bak_alpha5")==orig);fs::remove_all(dir);}
    {auto d=cfg::parse(v132(0,1,0));cfg::set(d,"ctrl_scheme","1");cfg::migrate(d,true);CHECK(kv(d)["ctrl_scheme"]=="1");}   // (a hand-set scheme in an old file)
    // --- reading the file: every outcome on its own, nothing is read as "empty" by mistake
    {fs::path dir=fs::temp_directory_path()/"cfgtest3";fs::remove_all(dir);fs::create_directories(dir);std::string t;
     CHECK(cfg::readFile(dir/"none.ini",t)==cfg::ReadStatus::Missing);
     writeAll(dir/"ok.ini",v132(1,1,1));CHECK(cfg::readFile(dir/"ok.ini",t)==cfg::ReadStatus::Ok&&t==v132(1,1,1));
     writeAll(dir/"empty.ini","");CHECK(cfg::readFile(dir/"empty.ini",t)==cfg::ReadStatus::Ok&&t.empty());   // an empty file is readable (and then "fresh", see migrate)
     fs::create_directories(dir/"folder.ini");CHECK(cfg::readFile(dir/"folder.ini",t)==cfg::ReadStatus::OpenFailed);   // a folder in the way
     writeAll(dir/"big.ini",std::string(5000,'x'));CHECK(cfg::readFile(dir/"big.ini",t,4096)==cfg::ReadStatus::TooLarge&&t.empty());
     CHECK(cfg::readFile(dir/"big.ini",t,8192)==cfg::ReadStatus::Ok&&t.size()==5000);
     fs::remove_all(dir);}
    // --- a file that cannot be backed up is never rewritten (tune.h checks backupOnce first): the alpha.4 backup keeps the first copy
    {fs::path dir=fs::temp_directory_path()/"cfgtest4";fs::remove_all(dir);fs::create_directories(dir);auto f=dir/"fpvdrone_settings8.ini";
     writeAll(f,"cfg_ver=2\nfmode=2\n");std::string orig=readAll(f);CHECK(cfg::backupOnce(f,".bak_alpha4"));writeAll(f,"cfg_ver=4\nfmode=3\n");
     CHECK(cfg::backupOnce(f,".bak_alpha4")&&readAll(dir/"fpvdrone_settings8.ini.bak_alpha4")==orig);fs::remove_all(dir);}
    // --- state model: every combination derives, and the table of concept 3.2 holds
    {int n=0,invalid=0;
     for(int cm=0;cm<3;cm++)for(int landing=0;landing<2;landing++)for(int fl=0;fl<2;fl++)for(int ac=0;ac<2;ac++)for(int fm=0;fm<5;fm++)for(int view=0;view<4;view++)for(int cin=0;cin<2;cin++)for(int lay=0;lay<2;lay++){
        state::Legacy l;l.chaseMode=cm;l.landing=landing;l.freeLand=fl;l.acroActive=ac;l.fmode=fm;l.view=view;l.layout=lay;l.cinema=cin;
        state::Settings s;s.ccManual=cin;auto st=state::derive(l,s);n++;   // (alpha.4: the stored cc_manual is the live value, 1 = Free Look; Legacy::cinema is no longer read)
        CHECK(int(st.fm)==fm&&int(st.cv)==view&&int(st.cl)==lay);
        CHECK((cm==2)==(st.ap==state::Autopilot::Follow)&&(cm==1)==(st.ap==state::Autopilot::Watch));
        if(cm==0&&!landing&&!fl)CHECK(st.ap==state::Autopilot::Manual);
        if(st.ap==state::Autopilot::Land)CHECK(st.cc==state::CameraControl::Fixed);
        if(cm>0)CHECK(st.cc==state::CameraControl::TargetLock);                                           // default cc_auto
        if(cm==0&&!landing&&!fl)CHECK((st.cc==state::CameraControl::FreeLook)==(cin&&!ac&&fm==0));
        if(cm==0&&!landing&&!fl){state::Settings t;t.ccManual=2;auto st2=state::derive(l,t);CHECK((st2.cc==state::CameraControl::TargetLock)==(!ac&&fm==0));if(ac||fm!=0)CHECK(st2.cc==state::CameraControl::Fixed);}   // Target Lock only in Stabilized, acro cameras are fixed
        // 1.3.2 switches acro off when a rider is locked: acro + Watch / Follow is the only invalid pair
        if(!state::valid(st,ac))invalid++;
        CHECK(state::valid(st,ac)==!(ac&&cm>0));}
     printf("%d state combinations, %d flagged invalid (acro + Watch/Follow)\n",n,invalid);}
    // --- alpha.4: horizon stabilization defaults: a new profile gets the suggested values, an existing file without the keys keeps its look (0 %)
    {CHECK(cfg::horizonDefault(false,false,50.f)==50.f);          // no file: suggested value
     CHECK(cfg::horizonDefault(true,false,50.f)==0.f);            // file of 1.3.x / alpha.2 / alpha.3: no such key -> 0 %, the inactive horizon_lock=1 is not read
     CHECK(cfg::horizonDefault(true,true,50.f)==50.f);            // the key is there: the caller reads its value
     auto d=cfg::parse(v132(1,0,0));auto r=cfg::migrate(d,true);CHECK(r.migrated&&cfg::find(d,"horizon_lock")&&!cfg::find(d,"hz_stab")&&!cfg::find(d,"hz_follow"));}   // migration adds the old inactive key, never an hz_* key
    // out-of-range stored values are clamped
    {state::Legacy l;l.chaseMode=2;state::Settings s;s.ccAuto=9;s.returnManual=-4;auto st=state::derive(l,s);CHECK(int(st.cc)==2&&int(st.rb)==0);l.fmode=77;l.view=-3;st=state::derive(l,s);CHECK(int(st.fm)==4);}
    // --- alpha.5d / 5e / 5f / 6: no format change after cfg_ver 4. A file of any of them is read as it is, migrated NOT, nothing lost; keys of a newer plugin and keys of the next milestones are kept
    {std::string base4=v132(1,0,0)+"cfg_ver=4\nalt_ctrl=1\nvtrack=100\nman_indep=1\nshot_preset=1\nhint_mode=1\n";
     const char* later[]={"","dz_l=26\ndz_r=20\ndz_t=30\nin_sens=120\nin_curve=40\ncam_sens=60\nac_dz=12\nyaw_sens=55\nhold_k=150\nstep_zoom=1\nswap_sticks=0\nctrl_profile=1\nmenu_tap=1\nin_diag=0\nctl_preset=0\n","key_menu=45\n"};
     std::string all=base4;for(auto l:later)all+=l;
     for(int mask=0;mask<8;mask++){std::string t=base4;for(int i=0;i<3;i++)if(mask&(1<<i))t+=later[i];t+="zz_future_key=7\n";auto d=cfg::parse(t);auto before=kv(d);auto r=cfg::migrate(d,true);
        CHECK(!r.migrated&&!r.future&&r.from==cfg::VERSION);auto after=kv(d);for(auto& e:before)CHECK(after[e.first]==e.second);CHECK(after.size()==before.size());
        auto known=[](const char* k){return std::string(k)!="zz_future_key";};auto un=cfg::unknown(d,known);bool kept=false;for(auto& u:un)if(u.find("zz_future_key")==0)kept=true;CHECK(kept);}
     // a file of a newer plugin (cfg_ver 5, e.g. a later alpha) is read but never rewritten in this format
     auto d5=cfg::parse(base4+"cfg_ver=5\n");auto r5=cfg::migrate(d5,true);CHECK(r5.future&&!r5.migrated);
     // the file of 1.3.2 / alpha.4 / 5c migrates once, the second run does nothing (repeatable), the backup suffix is chosen by the version it came from
     for(int ver:{1,2,3}){std::string t=v132(1,0,0);if(ver>=2)t+="cfg_ver="+std::to_string(ver)+"\n";auto d=cfg::parse(t);auto r=cfg::migrate(d,true);CHECK(r.migrated&&r.from==(ver==1?0:ver));auto r2=cfg::migrate(d,true);CHECK(!r2.migrated&&cfg::version(d)==cfg::VERSION);}
     printf("alpha.5d-6: files at cfg_ver 4 with / without the 5f and 6 keys and an unknown key: not migrated, nothing lost, unknown key kept; newer file protected; 1.3.2 / 2 / 3 migrate once\n");}
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"cfg test ok\n");return bad!=0;
}
