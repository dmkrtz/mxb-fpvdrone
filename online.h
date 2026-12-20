#pragma once
// Online: see the drones of other players on the same game server, and let them see yours.
// Off until the player agrees (F8 > Online). Everything goes to our own relay at fpv.mxb-mods.com:
//   1. Room token: POST https://servers.mxb-mods.com/api/voice/join with "scope":"fpv" (like TrackTalk: server name,
//      track, rider name, Steam GUID and race number from the game). The token names the room (the game server),
//      the race number and the GUID; the relay checks it, so nobody can send as someone else or into a foreign room.
//   2. Own Studio drone (rtmodel): PUT https://fpv.mxb-mods.com/relay/model (Bearer token) -> its id (content hash).
//   3. WebSocket wss://fpv.mxb-mods.com/relay/ws: hello (token, name, model id), then 20 poses a second while the
//      own drone flies (28 bytes: position, heading, pitch, bank). The relay forwards them to the others in the room.
//   4. Other players' drones: their model id comes with join / model messages; the file is fetched once
//      (GET /relay/model/<id>, Bearer token, only for models in use in the same room), checked like an import
//      (rtmodel::parse) and kept in mxb_fpvdrone\cache\<id>.json. Cached drones are only ever drawn at the player
//      who flies them: they never show up in Load drone and are not used as the own drone.
// Threads: one network thread (join, upload, connect, receive) and one sender (poses, refresh, downloads). The
// game thread only copies data in and out under a lock (tick / draw). stop() ends both before a core reload.
// relay/PROTOCOL.md describes the protocol.
#include <winhttp.h>
#include <map>
#include <memory>
#include <mutex>
#include <ctime>
#include <algorithm>
namespace online {
static const wchar_t* API_HOST=L"servers.mxb-mods.com";
static const wchar_t* RELAY_HOST=L"fpv.mxb-mods.com";
#define FPV_UA L"MXB-FPVDrone/" FPV_VERSION_W
#define FPV_VERSION_W2(x) L##x
#define FPV_VERSION_W1(x) FPV_VERSION_W2(x)
#define FPV_VERSION_W FPV_VERSION_W1(FPV_VERSION)

// ---- shared between the game thread and the network threads (all under mx) ----
struct Want{bool on=false;std::string rider,server,track,trackId,guid,addr;int num=-1,lanPort=0;bool ready=false;std::string modelText;unsigned modelVer=0;
    std::string key()const{return server+"|"+track+"|"+std::to_string(num)+"|"+guid+"|"+addr;}};
struct Sample{float p[6];ULONGLONG t;float cam[2];bool hasCam;};   // cam: FPV part pan / tilt (deg) when the sender has it (O14)
struct Peer{std::string name,model;Sample s[8];int n=0;ULONGLONG seen=0;};
static std::mutex mx;
static Want want;                       // game thread -> network
static bool poseFresh=false;static float pose[6],poseCam[2];static unsigned char poseFlags=0;   // game thread -> sender
static std::map<int,Peer> peers;        // network -> game thread
static std::map<std::string,std::shared_ptr<rtmodel::Model>> models;   // id -> checked model (cache)
static std::string status="Off.";       // network -> page
static std::string iid;                 // install id (random, only for the API's rate limit)
static HANDLE netThread=nullptr;
static volatile LONG quit=0,running=0,sendQuit=0;
static HINTERNET wsSession=nullptr,ws=nullptr;   // the live socket (closed by stop() to end a waiting receive)
static std::mutex sendMx;               // one send at a time on the socket
static std::string token;static long long tokenExp=0;static std::string joinedKey;
static std::string ownModelId;static unsigned ownModelVer=0;
static std::vector<std::string> fetchQueue;
static std::wstring cacheDir;
static void setStatus(const std::string& s){std::lock_guard<std::mutex> g(mx);status=s;}

static std::string jesc(const std::string& s){std::string o="\"";for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=char(c);}else if(c<0x20){char t[8];snprintf(t,sizeof t,"\\u%04x",c);o+=t;}else o+=char(c);}return o+"\"";}
static bool validId(const std::string& h){if(h.size()!=32)return false;for(char c:h)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}

// One HTTPS request (blocking, short timeouts). Returns the status code (0 = no answer).
static int https(const wchar_t* host,const wchar_t* verb,const std::wstring& path,const std::string& body,const std::string& bearer,std::string& answer,size_t cap=300000){
    answer.clear();int status=0;
    HINTERNET s=WinHttpOpen(FPV_UA,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET c=s?WinHttpConnect(s,host,INTERNET_DEFAULT_HTTPS_PORT,0):nullptr;
    HINTERNET r=c?WinHttpOpenRequest(c,verb,path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr;
    if(r){
        WinHttpSetTimeouts(r,3000,3000,4000,4000);
        std::wstring hdr=L"Content-Type: application/json\r\n";
        if(!bearer.empty()){hdr+=L"Authorization: Bearer ";for(char ch:bearer)hdr+=wchar_t((unsigned char)ch);hdr+=L"\r\n";}
        if(WinHttpSendRequest(r,hdr.c_str(),DWORD(-1),body.empty()?WINHTTP_NO_REQUEST_DATA:(LPVOID)body.data(),DWORD(body.size()),DWORD(body.size()),0)&&WinHttpReceiveResponse(r,nullptr)){
            DWORD code=0,sz=sizeof code;
            WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&code,&sz,WINHTTP_NO_HEADER_INDEX);
            status=int(code);char buf[4096];DWORD got=0;
            while(answer.size()<cap&&WinHttpReadData(r,buf,sizeof buf,&got)&&got)answer.append(buf,got);
        }
    }
    if(r)WinHttpCloseHandle(r);if(c)WinHttpCloseHandle(c);if(s)WinHttpCloseHandle(s);
    return status;
}
static std::string jstr(const rtmodel::V& v,const char* k){auto x=v.get(k);return x&&x->t=='s'?x->s:std::string();}
static double jnum(const rtmodel::V& v,const char* k,double d=0){auto x=v.get(k);return x&&x->t=='n'?x->n:d;}

// ---- 1. room token ----
static bool join(const Want& w){
    std::string body="{\"format\":1,\"install_id\":\""+iid+"\",\"client\":\"fpvdrone/" FPV_VERSION "\",\"scope\":\"fpv\",\"guid\":"+jesc(w.guid)+
        ",\"name\":"+jesc(w.rider)+",\"num\":"+std::to_string(w.num)+",\"server\":{\"name\":"+jesc(w.server)+",\"track\":"+jesc(w.track)+",\"track_id\":"+jesc(w.trackId)+
        ",\"addr\":"+(w.addr.empty()?std::string("null"):jesc(w.addr))+(w.lanPort>0?",\"lan_port\":"+std::to_string(w.lanPort):std::string())+"}}";
    std::string a;int st=https(API_HOST,L"POST",L"/api/voice/join",body,"",a,8192);
    rtmodel::Rd rd{a};rtmodel::V v=rd.val();
    if(st==200&&!rd.bad&&v.t=='o'&&!jstr(v,"token").empty()){
        std::lock_guard<std::mutex> g(mx);token=jstr(v,"token");tokenExp=(long long)jnum(v,"expires");return true;}
    std::string e=(!rd.bad&&v.t=='o')?jstr(v,"error"):std::string();
    setStatus(st==404?"Waiting: this server is not in the server list yet (it shows up within a few minutes).":
              st==409?"Waiting: the server name is not unique or your race number is taken (retrying).":
              st==503?"The online service is paused right now (retrying later).":
              st==0?"No connection to servers.mxb-mods.com (retrying).":"Could not join the room ({0}).\x1f"+std::to_string(st)+(e.empty()?"":" "+e.substr(0,40)));
    return false;
}
static void leave(){
    if(iid.empty())return;std::string a;https(API_HOST,L"POST",L"/api/voice/leave","{\"install_id\":\""+iid+"\"}","",a,1024);}

// ---- 2. own model ----
static std::string uploadModel(const std::string& text,const std::string& tok){
    std::string a;int st=https(RELAY_HOST,L"PUT",L"/relay/model",text,tok,a,4096);
    rtmodel::Rd rd{a};rtmodel::V v=rd.val();
    if((st==200||st==201)&&!rd.bad&&v.t=='o'){auto h=jstr(v,"hash");if(validId(h))return h;}
    return "";
}

// ---- 4. other players' models (cache) ----
static void haveModel(const std::string& id){   // queue a download if it is neither in memory nor on disk
    if(!validId(id))return;
    {std::lock_guard<std::mutex> g(mx);if(models.count(id))return;}
    std::string text;
    if(auto f=_wfopen((cacheDir+L"\\"+std::wstring(id.begin(),id.end())+L".json").c_str(),L"rb")){char b[4096];size_t n;while(text.size()<=rtmodel::MAX_BYTES&&(n=fread(b,1,sizeof b,f))>0)text.append(b,n);fclose(f);}
    if(!text.empty()){auto m=std::make_shared<rtmodel::Model>();if(rtmodel::parse(text,*m).ok){std::lock_guard<std::mutex> g(mx);models[id]=m;return;}}
    std::lock_guard<std::mutex> g(mx);
    if(std::find(fetchQueue.begin(),fetchQueue.end(),id)==fetchQueue.end()&&fetchQueue.size()<32)fetchQueue.push_back(id);
}
static void fetchOne(const std::string& id,const std::string& tok){
    std::string a;int st=https(RELAY_HOST,L"GET",L"/relay/model/"+std::wstring(id.begin(),id.end()),"",tok,a,rtmodel::MAX_BYTES+1);
    auto m=std::make_shared<rtmodel::Model>();
    if(st!=200||!rtmodel::parse(a,*m).ok){m.reset();}   // a bad file stays unused (that player shows as the built-in quad)
    else{CreateDirectoryW(cacheDir.c_str(),nullptr);
        if(auto f=_wfopen((cacheDir+L"\\"+std::wstring(id.begin(),id.end())+L".json").c_str(),L"wb")){fwrite(a.data(),1,a.size(),f);fclose(f);}}
    std::lock_guard<std::mutex> g(mx);models[id]=m;   // (nullptr: tried, not usable - no retry this session)
}

// ---- 3. the socket ----
static bool wsSend(const void* p,DWORD n,bool text){
    std::lock_guard<std::mutex> g(sendMx);if(!ws)return false;
    return WinHttpWebSocketSend(ws,text?WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE:WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,(PVOID)p,n)==NO_ERROR;}
static bool wsText(const std::string& s){return wsSend(s.data(),DWORD(s.size()),true);}
static HINTERNET wsOpen(){
    HINTERNET s=WinHttpOpen(FPV_UA,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET c=s?WinHttpConnect(s,RELAY_HOST,INTERNET_DEFAULT_HTTPS_PORT,0):nullptr;
    HINTERNET r=c?WinHttpOpenRequest(c,L"GET",L"/relay/ws",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr;
    HINTERNET w=nullptr;
    if(r){WinHttpSetTimeouts(r,3000,3000,4000,4000); // bound the HTTP upgrade even if shutdown races it
        if(WinHttpSetOption(r,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0)&&WinHttpSendRequest(r,WINHTTP_NO_ADDITIONAL_HEADERS,0,nullptr,0,0,0)&&WinHttpReceiveResponse(r,nullptr)){
            DWORD code=0,sz=sizeof code;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&code,&sz,WINHTTP_NO_HEADER_INDEX);
            if(code==101){
                // Restore the original idle receive behaviour for the upgraded socket.
                WinHttpSetTimeouts(r,3000,3000,4000,0);
                w=WinHttpWebSocketCompleteUpgrade(r,0);
            }}
        WinHttpCloseHandle(r);}
    if(c)WinHttpCloseHandle(c);
    if(!w){if(s)WinHttpCloseHandle(s);return nullptr;}
    std::lock_guard<std::mutex> g(sendMx);wsSession=s;ws=w;return w;
}
static void wsClose(){std::lock_guard<std::mutex> g(sendMx);if(ws){WinHttpCloseHandle(ws);ws=nullptr;}if(wsSession){WinHttpCloseHandle(wsSession);wsSession=nullptr;}}

static void onText(const std::string& msg){
    rtmodel::Rd rd{msg};rtmodel::V v=rd.val();if(rd.bad||v.t!='o')return;
    std::string t=jstr(v,"t");
    auto addPeer=[&](const rtmodel::V& p){int id=int(jnum(p,"id",-1));if(id<0)return;std::string m=jstr(p,"model");
        {std::lock_guard<std::mutex> g(mx);auto& q=peers[id];q.name=jstr(p,"name").substr(0,24);q.model=validId(m)?m:"";}
        if(validId(m))haveModel(m);};
    if(t=="welcome"){{std::lock_guard<std::mutex> g(mx);peers.clear();}
        if(auto ps=v.get("peers");ps&&ps->t=='a')for(auto& p:ps->a)if(p.t=='o')addPeer(p);}
    else if(t=="join")addPeer(v);
    else if(t=="leave"){std::lock_guard<std::mutex> g(mx);peers.erase(int(jnum(v,"id",-1)));}
    else if(t=="model"){int id=int(jnum(v,"id",-1));std::string m=jstr(v,"model");
        {std::lock_guard<std::mutex> g(mx);auto it=peers.find(id);if(it!=peers.end())it->second.model=validId(m)?m:"";}
        if(validId(m))haveModel(m);}
    else if(t=="error"){std::string e=jstr(v,"error");setStatus("The relay closed the connection ({0}).\x1f"+e.substr(0,20));}
}
static void onBinary(const unsigned char* b,DWORD n){
    int id;Sample s;if(!rig::decodePose(b,n,id,s.p,s.cam,s.hasCam))return;s.t=GetTickCount64();   // (rig.h, tested in tools/rig_test.cpp)
    std::lock_guard<std::mutex> g(mx);auto it=peers.find(id);if(it==peers.end())return;
    auto& q=it->second;if(q.n==8){memmove(q.s,q.s+1,7*sizeof(Sample));q.n=7;}q.s[q.n++]=s;q.seen=s.t;
}

// The sender: poses (20 / s while the own drone flies), token refresh, own model change, downloads.
static DWORD WINAPI sendLoop(LPVOID){
    ULONGLONG nextPose=0,lastSent=0;
    while(!quit&&!sendQuit){
        Sleep(10);if(quit||sendQuit)break;
        auto now=GetTickCount64();
        if(now>=nextPose){nextPose=now+50;
            float p[6],pc[2];bool fresh;unsigned char fl;{std::lock_guard<std::mutex> g(mx);fresh=poseFresh;poseFresh=false;memcpy(p,pose,sizeof p);memcpy(pc,poseCam,sizeof pc);fl=poseFlags;}
            if(fresh){unsigned char b[rig::POSE_LEN];rig::encodePose(p,pc,fl,b);if(wsSend(b,rig::POSE_LEN,false))lastSent=now;}
            else if(now-lastSent>5000){if(wsText("{\"t\":\"ping\"}"))lastSent=now;}}   // keep-alive while the own drone is parked
        // token: a new one 2 minutes before it runs out
        Want w;std::string tok;long long exp;{std::lock_guard<std::mutex> g(mx);w=want;tok=token;exp=tokenExp;}
        if(exp&&exp-(long long)time(nullptr)<120){static ULONGLONG nextTry;if(now>=nextTry){nextTry=now+20000;
            if(join(w)){std::lock_guard<std::mutex> g(mx);tok=token;}wsText("{\"t\":\"refresh\",\"token\":"+jesc(tok)+"}");}}
        // own drone changed (Load drone / back to the built-in quad)
        if(w.modelVer!=ownModelVer){ownModelVer=w.modelVer;
            std::string id=w.modelText.empty()?std::string():uploadModel(w.modelText,tok);
            ownModelId=id;wsText("{\"t\":\"model\",\"model\":"+jesc(id)+"}");}
        // one download per round
        std::string next;{std::lock_guard<std::mutex> g(mx);if(!fetchQueue.empty()){next=fetchQueue.front();fetchQueue.erase(fetchQueue.begin());}}
        if(!next.empty())fetchOne(next,tok);
    }
    return 0;
}
// The network thread: wait for a room, join, upload, connect, then receive until the room changes or stop().
static DWORD WINAPI netLoop(LPVOID){
    std::string key;
    while(!quit){
        Want w;{std::lock_guard<std::mutex> g(mx);w=want;}
        if(!w.on){setStatus("Off.");Sleep(300);continue;}
        // (a caster joining by replay / spectator mode has no race number and often no server name in EventInit:
        //  the address found from the game's packets is enough, the number goes as 0)
        if(w.server.empty()&&w.addr.empty()&&w.lanPort<=0){setStatus("Waiting for a multiplayer server (online works on servers only).");Sleep(500);continue;}
        if(w.guid.empty()){setStatus("Waiting: no Steam ID (is Steam running?).");Sleep(1000);continue;}
        if(w.num<0){setStatus("Waiting for your race number (ride a moment on the track).");Sleep(500);continue;}
        if(!w.ready){setStatus("Finding the server's address...");Sleep(500);continue;}
        setStatus("Joining the room...");
        if(!join(w)){for(int i=0;i<200&&!quit;i++)Sleep(100);continue;}
        if(quit)break;
        std::string tok;{std::lock_guard<std::mutex> g(mx);tok=token;}
        std::string mid=w.modelText.empty()?std::string():uploadModel(w.modelText,tok);
        ownModelVer=w.modelVer;ownModelId=mid;
        key=w.key();
        setStatus("Connecting to the relay...");
        if(quit)break;
        if(!wsOpen()){setStatus("Could not reach the relay at fpv.mxb-mods.com (retrying).");for(int i=0;i<100&&!quit;i++)Sleep(100);continue;}
        if(quit){wsClose();break;}
        if(!wsText("{\"t\":\"hello\",\"v\":1,\"token\":"+jesc(tok)+",\"name\":"+jesc(w.rider.substr(0,24))+",\"model\":"+jesc(mid)+"}")){wsClose();continue;}
        setStatus("Online.");
        InterlockedExchange(&sendQuit,0);
        HANDLE snd=CreateThread(nullptr,0,sendLoop,nullptr,0,nullptr);
        if(!snd){wsClose();Sleep(100);continue;}
        std::string msg;std::vector<unsigned char> buf(70000);
        while(!quit){
            HINTERNET h;{std::lock_guard<std::mutex> g(sendMx);h=ws;}if(!h)break;
            DWORD got=0;WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
            if(WinHttpWebSocketReceive(h,buf.data(),DWORD(buf.size()),&got,&type)!=NO_ERROR)break;
            if(type==WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)break;
            if(type==WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE){if(msg.size()<65536)msg.append((char*)buf.data(),got);continue;}
            if(type==WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE){msg.append((char*)buf.data(),got);onText(msg);msg.clear();continue;}
            if(type==WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)onBinary(buf.data(),got);
            // the room changed (other server / track / number): reconnect
            Want w2;{std::lock_guard<std::mutex> g(mx);w2=want;}
            if(!w2.on||w2.key()!=key)break;
        }
        // end of this connection: stop the sender, close, forget the room
        InterlockedExchange(&sendQuit,1);wsClose();
        // Only the worker waits here. Never reuse sender state until the old sender has exited.
        while(WaitForSingleObject(snd,INFINITE)!=WAIT_OBJECT_0)Sleep(100);
        CloseHandle(snd);
        {std::lock_guard<std::mutex> g(mx);peers.clear();token.clear();tokenExp=0;}
        leave();
        if(!quit){setStatus("Connection closed (reconnecting).");for(int i=0;i<50&&!quit;i++)Sleep(100);}
    }
    return 0;
}

// ---- game thread ----
static std::string installId(const std::wstring& dir){
    std::wstring f=dir+L"\\fpvdrone_install.id";char b[40]={};
    if(auto h=_wfopen(f.c_str(),L"r")){fgets(b,sizeof b,h);fclose(h);}
    std::string s(b);while(!s.empty()&&(s.back()=='\n'||s.back()=='\r'))s.pop_back();
    if(validId(s))return s;
    GUID g;CoCreateGuid(&g);char o[40];
    snprintf(o,sizeof o,"%08lx%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x",g.Data1,g.Data2,g.Data3,g.Data4[0],g.Data4[1],g.Data4[2],g.Data4[3],g.Data4[4],g.Data4[5],g.Data4[6],g.Data4[7]);
    if(auto h=_wfopen(f.c_str(),L"w")){fputs(o,h);fclose(h);}
    return o;
}
// Own one DLL reference for the entire network tree. A slow HTTP request may
// outlive the loader's detach timeout. Release only after both threads have
// finished using core code (including destruction of netLoop locals).
static DWORD WINAPI runNetwork(LPVOID module){
    DWORD result=netLoop(nullptr);
    FreeLibraryAndExitThread(static_cast<HMODULE>(module),result);
}
static void start(){
    if(running)return;
    cacheDir=std::wstring(H->root)+L"\\cache";
    iid=installId(H->root);
    InterlockedExchange(&quit,0);
    HMODULE self=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           reinterpret_cast<LPCWSTR>(&runNetwork),&self))return;
    netThread=CreateThread(nullptr,0,runNetwork,self,0,nullptr);
    if(!netThread)FreeLibrary(self);
    if(netThread)InterlockedExchange(&running,1);
}
// The game thread owns netThread. During a pending stop keep running set:
// toggling Online back on must not restart over a still-active worker.
static bool stop(DWORD wait=4000){
    if(!running)return true;
    if(!InterlockedExchange(&quit,1))wsClose();
    if(!netThread)return false;
    if(WaitForSingleObject(netThread,wait)!=WAIT_OBJECT_0){
        if(wait){ // final detach/shutdown only: the worker owns its DLL reference
            fx::note("online: deferred shutdown, worker keeps core loaded\n");
            CloseHandle(netThread);netThread=nullptr;
        }
        return false;
    }
    CloseHandle(netThread);netThread=nullptr;
    InterlockedExchange(&running,0);
    std::lock_guard<std::mutex> g(mx);peers.clear();
    return true;
}
// The game server's address (loader ABI 8, netwatch.h): every 5 s the public destination with the most packets
// (at least 5 in 5 s), as in TrackTalk. A server in the own network: its port (the API completes the address).
static bool publicIp(unsigned nip,unsigned short port){
    auto b=(const unsigned char*)&nip;unsigned a0=b[0],a1=b[1];
    if((!a0&&!a1&&!b[2]&&!b[3])||a0==10||a0==127||a0==0||a0>=224||(a0==172&&a1>=16&&a1<32)||(a0==192&&a1==168)||(a0==169&&a1==254)||(a0==100&&a1>=64&&a1<128))return false;
    return port!=53&&port!=54200;   // (DNS, the master server)
}
static std::string srvAddr;static int srvLan=0;
// TrackTalk in the game (plugin order MXB-UI > TrackTalk > FPV Drone): its API (TrackTalk_State, "server", 1.0.30+)
// gives the address it found; the drone then never watches the packets itself. Older TrackTalk: room by name.
typedef int(*TrackTalkState)(char*,int);
static TrackTalkState trackTalk(){static HMODULE m;static TrackTalkState f;if(!m){m=GetModuleHandleW(L"mxb_tracktalk.dlo");if(m)f=(TrackTalkState)(void*)GetProcAddress(m,"TrackTalk_State");}return f;}
static bool fromTrackTalk(bool inEvent){
    if(!GetModuleHandleW(L"mxb_tracktalk.dlo"))return false;
    static ULONGLONG next;auto now=GetTickCount64();if(now<next)return true;next=now+2000;
    std::string a;int lp=0;
    if(auto f=trackTalk();f&&inEvent){std::vector<char> b(8192);int n=f(b.data(),int(b.size()));
        if(n>0){rtmodel::Rd rd{std::string(b.data(),size_t(n))};rtmodel::V v=rd.val();
            if(!rd.bad&&v.t=='o')if(auto sv=v.get("server");sv&&sv->t=='o'){a=jstr(*sv,"addr");lp=int(jnum(*sv,"lan_port"));}}}
    if(a.size()>40)a.clear();
    if(a!=srvAddr&&!a.empty())fx::note("online: server address from TrackTalk\n");
    srvAddr=a;srvLan=lp>0&&lp<65536?lp:0;return true;
}
// The own Steam ID (and name) from Steam itself, as MXB-UI does (steam_api64.dll of the game, flat API): when the game gives no
// EventInit (joining as a spectator from the server list) there is no GUID and no rider name from it. GUID = "FF" + SteamID64 in hex.
static std::string steamGuid,steamName;
static void steamAsk(){
    static ULONGLONG next;static int tries;auto now=GetTickCount64();
    if(!steamGuid.empty()||now<next||tries>=12)return;next=now+5000;tries++;
    HMODULE sa=GetModuleHandleW(L"steam_api64.dll");if(!sa){fx::note("online: no steam_api64.dll (standalone game)\n");tries=12;return;}
    typedef void*(__cdecl* FnCreate)(const char*);typedef int(__cdecl* FnHandle)();typedef void*(__cdecl* FnGet)(void*,int,int,const char*);
    typedef unsigned long long(__cdecl* FnSid)(void*);typedef const char*(__cdecl* FnPersona)(void*);
    auto create=(FnCreate)(void*)GetProcAddress(sa,"SteamInternal_CreateInterface");auto hu=(FnHandle)(void*)GetProcAddress(sa,"SteamAPI_GetHSteamUser");auto hp=(FnHandle)(void*)GetProcAddress(sa,"SteamAPI_GetHSteamPipe");
    auto getUser=(FnGet)(void*)GetProcAddress(sa,"SteamAPI_ISteamClient_GetISteamUser");auto getFr=(FnGet)(void*)GetProcAddress(sa,"SteamAPI_ISteamClient_GetISteamFriends");
    auto sid=(FnSid)(void*)GetProcAddress(sa,"SteamAPI_ISteamUser_GetSteamID");auto pers=(FnPersona)(void*)GetProcAddress(sa,"SteamAPI_ISteamFriends_GetPersonaName");
    if(!create||!hu||!hp||!getUser||!sid){fx::note("online: steam_api64.dll lacks the flat API\n");tries=12;return;}
    void* client=create("SteamClient017");if(!client)return;
    void* u=nullptr;for(const char* v:{"SteamUser020","SteamUser019","SteamUser018","SteamUser017"})if(!u)u=getUser(client,hu(),hp(),v);
    if(!u)return;
    unsigned long long id=sid(u);if(!id)return;
    char b[24];snprintf(b,sizeof b,"FF%016llX",id);steamGuid=b;
    if(getFr&&pers)if(void* f=getFr(client,hu(),hp(),"SteamFriends015"))if(const char* n=pers(f))steamName=n;
    fx::note("online: own Steam ID from Steam (%s...)\n",steamGuid.substr(0,6).c_str());
}
static bool ttFallback=false;   // TrackTalk is there but found no address (it only looks inside an event): the drone watches the packets itself
static void watchAddr(bool inEvent){
    if(!inEvent)ttFallback=false;
    if(!ttFallback&&fromTrackTalk(inEvent)){
        static ULONGLONG t0;auto now=GetTickCount64();
        if(inEvent&&srvAddr.empty()&&!srvLan){if(!t0)t0=now;else if(now-t0>8000){ttFallback=true;t0=0;fx::note("online: TrackTalk gave no server address - the drone watches the game's packets itself\n");}}else t0=0;
        return;}
    auto net=H->abi>=8?H->net:nullptr;if(!net){srvAddr.clear();srvLan=0;return;}
    static long prev[32];static ULONGLONG next;static bool had;
    auto now=GetTickCount64();
    if(InterlockedExchange(&net->reset,0)||inEvent!=had){had=inEvent;memset(prev,0,sizeof prev);next=now+5000;srvAddr.clear();srvLan=0;return;}
    if(!inEvent||now<next)return;
    next=now+5000;
    long n=net->count<32?net->count:32,best=0,bestLan=0;int bi=-1;unsigned short lanPort=0;
    for(int i=0;i<n;i++){long c=net->d[i].n,d=c-prev[i];prev[i]=c;
        if(publicIp(net->d[i].ip,net->d[i].port)){if(d>best){best=d;bi=i;}}
        else if(net->d[i].port!=53&&net->d[i].port!=54200&&d>bestLan){bestLan=d;lanPort=net->d[i].port;}}
    if(bi<0&&bestLan>=2&&!srvLan){srvLan=lanPort;fx::note("online: the server is in the own network (port %u)\n",unsigned(lanPort));}
    if(bi>=0&&best>=5){auto b=(const unsigned char*)&net->d[bi].ip;char t[32];
        snprintf(t,sizeof t,"%u.%u.%u.%u:%u",b[0],b[1],b[2],b[3],unsigned(net->d[bi].port));
        if(srvAddr!=t){srvAddr=t;fx::note("online: server address found\n");}}
}
static unsigned modelVer=1;static bool lastActive=false;static unsigned lastStamp=0;
// Per frame: hand the room data and the own pose over, keep the threads running while Online is on.
static void tick(){
    bool on=tune::onlineOn&&H->abi>=7&&H->event;
    if(running&&(!on||quit)&&!stop(0)){setStatus("Disconnecting...");return;}
    if(!on){std::lock_guard<std::mutex> g(mx);want.on=false;status=H->abi>=7?"Off.":"Needs a game restart after the update (new loader).";srvAddr.clear();srvLan=0;}
    else{if(!running)start();if(H->abi>=8&&H->netStart&&H->net&&!H->net->state&&(!GetModuleHandleW(L"mxb_tracktalk.dlo")||ttFallback))H->netStart();steamAsk();}
    // own Studio drone: a new version number when it changes
    if(rtmodel::active!=lastActive||rtmodel::curStamp!=lastStamp){lastActive=rtmodel::active;lastStamp=rtmodel::curStamp;modelVer++;}
    std::lock_guard<std::mutex> g(mx);
    want.on=on;
    if(on){auto& e=*H->event;
        // in a session: the game told an event (stage), or a race feed runs (joining as a spectator from the server list gives no EventInit at all)
        const bool inSession=(H->stage&&*H->stage>=1)||chase::frame.count>0;
        watchAddr(inSession);
        // (waits up to 10 s for the address, then goes by the server name; a found address later moves to its room)
        {static std::string base;static ULONGLONG since;std::string b=std::string(e.server)+"|"+e.track+"|"+std::to_string(e.ownNum)+"|"+e.guid;
         if(b!=base){base=b;since=GetTickCount64();}
         want.ready=!srvAddr.empty()||srvLan>0||H->abi<8||GetTickCount64()-since>=10000;}
        want.rider=e.rider[0]?e.rider:steamName;want.server=e.server;want.track=e.track;want.trackId=e.trackId;want.guid=e.guid[0]?std::string(e.guid):steamGuid;
        {static ULONGLONG numSince;static unsigned numStamp;int n=e.ownNum;
         if(n<=0){const int st=H->stage?*H->stage:0;if(numStamp!=unsigned(e.stamp)||st!=2){numStamp=unsigned(e.stamp);numSince=GetTickCount64();}
            n=(st==2&&GetTickCount64()-numSince<10000)?-1:0;}   // spectating / replay: 0 at once; riding: up to 10 s for the number
         want.num=n;}
        want.addr=srvAddr;want.lanPort=srvLan;
        if(want.modelVer!=modelVer){want.modelVer=modelVer;want.modelText=rtmodel::active?rtmodel::curText:std::string();}}
    // own pose: only while the drone flies
    if(on&&drone::enabled){memcpy(pose,drone::drawn,sizeof pose);memcpy(poseCam,drone::drawnCam,sizeof poseCam);poseFlags=(acro::active&&acro::armed)?rig::FLAG_ARMED:0;poseFresh=true;}
    tune::onlineMsg=status;
    // diagnostics: one line whenever the inputs of the room change (what the game gave us, what is missing)
    if(on){static std::string lastD;char d[400];auto& e=*H->event;int st=H->stage?*H->stage:-1;
        snprintf(d,sizeof d,"stage=%d server=%s guid=%s(%s) num=%d addr=%s lan=%d ready=%d tt=%d status=%s",st,e.server[0]?"yes":"NO",e.guid[0]?"game":"NO",steamGuid.empty()?"steam NO":"steam ok",e.ownNum,srvAddr.empty()?"none":"found",srvLan,int(want.ready),int(GetModuleHandleW(L"mxb_tracktalk.dlo")!=nullptr),status.c_str());
        if(lastD!=d){lastD=d;fx::note("online: %s\n",d);}}
}
// The game drew its 3D view this frame (camera hook main pass): set by the core before drone::frame clears it.
static bool sceneSeen=false;
// Something to draw while the drone is off (the core then runs its overlay for us).
static bool wantsOverlay(){if(!running||quit||!sceneSeen||H->abi<8)return false;std::lock_guard<std::mutex> g(mx);return !peers.empty();}
// Draw the other drones (inside the overlay, after the own one): 100 ms in the past, linear between samples.
// Always, also while riding or spectating without the drone: then from the game's own camera.
static void draw(){
    if(!running||quit)return;
    struct D{float p[6];std::shared_ptr<rtmodel::Model> m;bool custom;float cam[2];bool hasCam;};
    std::vector<D> list;auto now=GetTickCount64();auto at=now-100;
    {std::lock_guard<std::mutex> g(mx);
     for(auto& kv:peers){auto& q=kv.second;if(!q.n||now-q.seen>3000)continue;
        D d{};int i=q.n-1;
        while(i>0&&q.s[i-1].t>at)i--;
        if(i>0&&q.s[i].t>at){auto& a=q.s[i-1];auto& b=q.s[i];float k=b.t>a.t?float(at-a.t)/float(b.t-a.t):1.f;k=std::clamp(k,0.f,1.f);
            for(int j=0;j<6;j++){float x=a.p[j],y=b.p[j];if(j>=3){float dd=y-x;while(dd>3.14159265f)dd-=6.2831853f;while(dd<-3.14159265f)dd+=6.2831853f;y=x+dd;}d.p[j]=x+(y-x)*k;}}
        else memcpy(d.p,q.s[q.n-1].p,sizeof d.p);
        {auto& l=q.s[q.n-1];d.hasCam=l.hasCam;memcpy(d.cam,l.cam,sizeof d.cam);   // the FPV pan / tilt (whole degrees, 20 a second, no new data on the wire):
         if(i>0&&q.s[i].t>at&&q.s[i-1].hasCam&&q.s[i].hasCam){auto& a=q.s[i-1];auto& b=q.s[i];float k=b.t>a.t?std::clamp(float(at-a.t)/float(b.t-a.t),0.f,1.f):1.f;   // alpha.5c: drawn between the two samples like the position
            d.hasCam=true;for(int j=0;j<2;j++)d.cam[j]=a.cam[j]+(b.cam[j]-a.cam[j])*k;}}
        if(!q.model.empty()){auto it=models.find(q.model);if(it!=models.end()&&it->second){d.m=it->second;d.custom=true;}}
        list.push_back(d);}}
    if(list.empty())return;
    // the camera of the image on screen: the own drone's, else the game's own (riding, spectating, replay)
    float view[16],eye[3];
    if(drone::enabled){if(!drone::init)return;memcpy(view,drone::drawnView,sizeof view);memcpy(eye,drone::camEye,sizeof eye);}
    else{if(!sceneSeen||H->abi<8)return;const float* W=H->camera->game;
        eye[0]=W[3];eye[1]=W[7];eye[2]=W[11];
        for(float x:eye)if(!std::isfinite(x))return;
        memset(view,0,sizeof view);view[15]=1;
        for(int r=0;r<3;r++)for(int c=0;c<3;c++)view[r*4+c]=W[r*4+c];
        for(int j=0;j<3;j++)for(int i=0;i<3;i++)view[12+j]-=view[i*4+j]*eye[i];
        for(int c=0;c<4;c++)view[c*4+2]=-view[c*4+2];}
    for(auto& d:list)try{model::drawRemote(d.p,d.custom?d.m.get():nullptr,view,eye,d.hasCam?d.cam:nullptr);}catch(...){}
}
static int peerCount(){std::lock_guard<std::mutex> g(mx);return int(peers.size());}
}
