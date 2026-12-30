#include "pb_fileops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <map>
using std::string;
static int bad=0;
#define CK(w,c) do{bool o=(c);printf("%s %s\n",o?"ok  ":"FAIL",w);if(!o)bad++;}while(0)
static string R;
static void sh(const string&c){if(system(c.c_str())){} }
static void put(const string&p,const string&t){sh("mkdir -p \"$(dirname '"+R+p+"')\"");FILE*f=fopen((R+p).c_str(),"wb");fwrite(t.data(),1,t.size(),f);fclose(f);}
static string get(const string&p){FILE*f=fopen((R+p).c_str(),"rb");if(!f)return "<none>";string s;char b[4096];size_t n;while((n=fread(b,1,4096,f))>0)s.append(b,n);fclose(f);return s;}
static bool is(const string&p){struct stat s;return lstat((R+p).c_str(),&s)==0;}
static PbSideEntry E(const string&p,bool d){PbSideEntry e;e.path=p;e.name=p.substr(p.rfind('/')+1);e.dir=d;struct stat s;if(!d&&stat(p.c_str(),&s)==0)e.size=s.st_size;return e;}
// a "server": a folder on the disk seen as a remote side; case sensitive, RENAME refuses a taken name
struct Net:PbFileSide{string root;int failRemove,failWrite;Net(const string&r):root(r),failRemove(0),failWrite(0){}
 bool local()const{return false;}
 bool list(const string&f,std::vector<PbSideEntry>&e){PbLocalSide l;if(!l.list(root+f,e)){error="no list";return false;}for(size_t i=0;i<e.size();i++)e[i].path=e[i].path.substr(root.size());return true;}
 bool read(const string&p,const string&t,PbSideProgress g,void*d){PbLocalSide l;return l.read(root+p,t,g,d);}
 bool write(const string&f,const string&d,const string&n,bool rep,PbSideProgress g,void*x){if(failWrite){error="full";return false;}PbLocalSide l;bool ok=l.write(f,root+d,n,rep,g,x);nameTaken=l.nameTaken;return ok;}
 bool remove(const string&p,bool d){if(failRemove){error="denied";return false;}PbLocalSide l;return l.remove(root+p,d);}
 bool makeFolder(const string&f,const string&n){PbLocalSide l;return l.makeFolder(root+f,n);}
 bool rename(const string&p,bool d,const string&f,const string&n){struct stat s;if(stat((root+f+"/"+n).c_str(),&s)==0){error="exists";return false;}PbLocalSide l;return l.rename(root+p,d,root+f,n);}
};
struct Stop:PbOpWatcher{int at;double after;Stop(int a,double b):at(a),after(b){}bool step(int f,int,const string&,double d,double){return !(f==at&&d>after);}};
static string tree(const string&p){FILE*f=popen(("cd '"+R+p+"' && find . | sort | tr '\\n' ' '").c_str(),"r");char b[8192];size_t n=fread(b,1,8191,f);b[n]=0;pclose(f);return b;}
static void mixed(const string&d){put(d+"/A/book.fb2","B1");put(d+"/A/pic.jpg","P");put(d+"/A/.hidden","H");put(d+"/A/in/deep/x.epub","X");sh("mkdir -p '"+R+d+"/A/empty'");put(d+"/one.txt","T");}
int main(int c,char**v){R=string(v[1])+"/";PbLocalSide L;string big(3000000,'z');
 for(int net=0;net<4;net++)for(int mv=0;mv<2;mv++){ // 0 l->l 1 l->n 2 n->l 3 n->n
  sh("rm -rf '"+R+"s' '"+R+"d' '"+R+"tmp'; mkdir -p '"+R+"d' '"+R+"tmp'");mixed("s");
  Net N(R+"s"),M(R+"d");bool fn=net>=2,tn=net==1||net==3;
  PbFileSide*f=fn?(PbFileSide*)&N:&L,*t=tn?(PbFileSide*)&M:&L;string fr=fn?"/":R+"s",to=tn?"/":R+"d";
  string pre=fn?"":R+"s";
  PbFileJob j(mv?PbFileJob::MOVE:PbFileJob::COPY,*f,t,false,R+"tmp");j.add(E(pre+"/A",true));PbSideEntry o=E(pre+"/one.txt",false);o.size=1;j.add(o);
  char w[99];sprintf(w,"kind %d move %d plan",net,mv);bool p=j.plan(fr,to,NULL);CK(w,p&&j.files()==5&&j.conflicts()==0);j.run(false,NULL);
  sprintf(w,"kind %d move %d whole tree there",net,mv);CK(w,(tree("d")==". ./A ./A/.hidden ./A/book.fb2 ./A/empty ./A/in ./A/in/deep ./A/in/deep/x.epub ./A/pic.jpg ./one.txt "&&j.done==5&&j.failed==0&&j.failure==0));
  sprintf(w,"kind %d move %d source",net,mv);CK(w,mv?tree("s")==". ":is("s/A/in/deep/x.epub")&&is("s/one.txt"));CK("nothing waits in tmp",tree("tmp")==". ");
  if(net==0){CK("paths told",j.placed.size()==5);}else CK("no paths of the reader told",j.placed.empty());}
 // conflicts, merge
 for(int rep=0;rep<2;rep++)for(int mv=0;mv<2;mv++){sh("rm -rf '"+R+"s' '"+R+"d'");mixed("s");put("d/A/book.fb2","OLD");put("d/A/own.fb2","own");
  PbFileJob j(mv?PbFileJob::MOVE:PbFileJob::COPY,L,&L,false,R);j.add(E(R+"s/A",true));CK("merge plan",j.plan(R+"s",R+"d",NULL)&&j.conflicts()==1);j.run(rep,NULL);
  CK("merge result",get("d/A/book.fb2")==(rep?"B1":"OLD")&&get("d/A/own.fb2")=="own"&&get("d/A/in/deep/x.epub")=="X"&&j.skipped==(rep?0:1));
  CK("skipped stays in the source",mv&&!rep?get("s/A/book.fb2")=="B1"&&!is("s/A/in"):mv?!is("s/A"):is("s/A/book.fb2"));}
 // cancel inside a file
 for(int mv=0;mv<2;mv++){sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/A/1.fb2","one");put("s/A/2.fb2",big);put("s/A/3.fb2","three");Net M(R+"d");
  PbFileJob j(mv?PbFileJob::MOVE:PbFileJob::COPY,L,&M,false,R);j.add(E(R+"s/A",true));CK("cancel plan",j.plan(R+"s","/",NULL));Stop s(2,1000);j.run(false,&s);
  CK("cancelled",j.cancelled&&j.failure==PB_OP_CANCELLED&&j.done==1);FILE*f=popen(("find '"+R+"d' -name '*.part'|wc -l").c_str(),"r");int n=9;if(fscanf(f,"%d",&n)){}pclose(f);CK("no .part left",n==0);CK("source of the rest stays",tree("s").find("3.fb2")!=string::npos&&is("s/A"));}
 // refusals
 sh("rm -rf '"+R+"s' '"+R+"d'");mixed("s");mixed("d");
 {PbFileJob j(PbFileJob::COPY,L,&L,false,R);j.add(E(R+"s/A",true));CK("same folder",!j.plan(R+"s",R+"s",NULL)&&j.failure==PB_OP_SAME_FOLDER);}
 {PbFileJob j(PbFileJob::MOVE,L,&L,false,R);j.add(E(R+"s/A",true));CK("into itself",!j.plan(R+"s",R+"s/A/in",NULL)&&j.failure==PB_OP_INTO_ITSELF);}
 {sh("rm -rf '"+R+"d/one.txt'; mkdir '"+R+"d/one.txt'");PbFileJob j(PbFileJob::COPY,L,&L,false,R);j.add(E(R+"s/one.txt",false));CK("folder in the place of a file",!j.plan(R+"s",R+"d",NULL)&&j.failure==PB_OP_NAME_TAKEN);}
 // names of a server that become one
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/a?.fb2","1");put("s/a*.fb2","2");put("s/A_.fb2","3");Net N(R+"s");PbFileJob j(PbFileJob::MOVE,N,&L,false,R);std::vector<PbSideEntry>e;N.list("/",e);for(size_t i=0;i<e.size();i++)j.add(e[i]);CK("names plan",j.plan("/",R+"d",NULL));j.run(true,NULL);
  FILE*f=popen(("cat '"+R+"d/'*|sort|tr -d '\\n'|fold -w1|sort|tr -d '\\n'").c_str(),"r");char b[99]={0};if(fgets(b,99,f)){}pclose(f);CK("three names, three files",string(b)=="123");printf("     %s\n",tree("d").c_str());}
 // the server renames; a taken name
 {sh("rm -rf '"+R+"s'");mixed("s");put("s/T/one.txt","old");Net N(R+"s");PbFileJob j(PbFileJob::MOVE,N,&N,true,R);PbSideEntry o=E("/one.txt",false);j.add(o);j.add(E("/A",true));CK("server rename plan",j.plan("/","/T",NULL)&&j.conflicts()==1);j.run(true,NULL);CK("server rename",get("s/T/one.txt")=="T"&&get("s/T/A/in/deep/x.epub")=="X"&&!is("s/A")&&!is("s/one.txt"));}
 // copied but not deleted; a write that fails keeps the source
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");mixed("s");Net N(R+"s");N.failRemove=1;PbFileJob j(PbFileJob::MOVE,N,&L,false,R);j.add(E("/one.txt",false));j.plan("/",R+"d",NULL);j.run(false,NULL);CK("not deleted is told",j.failure==PB_OP_REMOVE&&get("d/one.txt")=="T"&&j.error=="denied");}
 {sh("rm -rf '"+R+"d'; mkdir -p '"+R+"d'");Net M(R+"d");M.failWrite=1;PbFileJob j(PbFileJob::MOVE,L,&M,false,R);j.add(E(R+"s/A",true));j.plan(R+"s","/",NULL);j.run(false,NULL);CK("write fails: source whole, stops after three",j.failure==PB_OP_WRITE&&j.failed==3&&is("s/A/book.fb2")&&is("s/A/in/deep/x.epub")&&!is("s/A/empty"));}
 // delete
 {PbFileJob j(PbFileJob::REMOVE,L,NULL,false,R);j.add(E(R+"s/A",true));CK("delete plan counts all files",j.plan(R+"s","",NULL)&&j.files()==4);j.run(false,NULL);CK("deleted",!is("s/A")&&is("s/one.txt")&&j.gone.size()==4);}
 {PbOpFailure w;put("r/a.fb2","a");put("r/b.fb2","b");CK("rename onto another refused",!pbRenameLocal(R+"r/a.fb2","b.fb2",w)&&w==PB_OP_NAME_TAKEN&&get("r/b.fb2")=="b");CK("rename",pbRenameLocal(R+"r/a.fb2","c.fb2",w)&&get("r/c.fb2")=="a");}
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d' /dev/shm/fmx; rm -rf /dev/shm/fmx/*");mixed("s");string d="/dev/shm/fmx";PbFileJob j(PbFileJob::MOVE,L,&L,false,R);j.add(E(R+"s/A",true));CK("other storage plan",j.plan(R+"s",d,NULL));j.run(false,NULL);struct stat s;CK("moved to another storage",j.done==4&&!is("s/A")&&stat((d+"/A/in/deep/x.epub").c_str(),&s)==0&&stat((d+"/A/empty").c_str(),&s)==0);}
 // review, round 1
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/книга.fb2","new");put("d/Книга.FB2","old");Net M(R+"d");PbFileJob j(PbFileJob::MOVE,L,&M,false,R);j.add(E(R+"s/книга.fb2",false));CK("a name in other letters is a name taken",j.plan(R+"s","/",NULL)&&j.conflicts()==1);j.run(false,NULL);CK("left out: both stay",get("d/Книга.FB2")=="old"&&get("s/книга.fb2")=="new");}
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/Том.fb2","1");put("s/том.fb2","2");Net N(R+"s"),M(R+"d");PbFileJob j(PbFileJob::MOVE,N,&M,false,R);std::vector<PbSideEntry>e;N.list("/",e);for(size_t i=0;i<e.size();i++)j.add(e[i]);CK("two names of one server, plan",j.plan("/","/",NULL));j.run(true,NULL);CK("both files are there",tree("d").find("(2)")!=string::npos&&tree("s")==". ");}
 {sh("rm -rf '"+R+"s'");mixed("s");Net N(R+"s"),M(R+"s");PbFileJob j(PbFileJob::MOVE,N,&M,false,R);j.add(E("/one.txt",false));CK("one folder under two connections",!j.plan("/","/",NULL)&&j.failure==PB_OP_SAME_FOLDER);CK("the check folder is gone",tree("s").find("cr3-check")==string::npos);
  Net K(R+"s/A/in");PbFileJob k(PbFileJob::MOVE,N,&K,false,R);k.add(E("/A",true));CK("a folder into itself under two connections",!k.plan("/","/",NULL)&&k.failure==PB_OP_INTO_ITSELF);CK("the check folder is gone again",tree("s").find("cr3-check")==string::npos);}
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/a.fb2","short");Net N(R+"s");PbFileJob j(PbFileJob::MOVE,N,&L,false,R);PbSideEntry o=E("/a.fb2",false);o.size=5000;j.add(o);j.plan("/",R+"d",NULL);j.run(false,NULL);CK("a file cut short: the source stays",j.failure==PB_OP_READ&&get("s/a.fb2")=="short"&&tree("d")==". ");}
 {sh("rm -rf '"+R+"s' '"+R+"d'");mixed("s");mixed("d");PbFileJob j(PbFileJob::COPY,L,&L,false,R);j.add(E(R+"s/A",true));j.plan(R+"s",R+"d",NULL);CK("what is replaced is known",j.replaces(R+"d/A/book.fb2")&&!j.replaces(R+"d/one.txt"));}
 {struct NoFolder:Net{NoFolder(const string&r):Net(r){}bool makeFolder(const string&f,const string&n){return n!="bad"&&Net::makeFolder(f,n);}};sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");for(int i=0;i<5;i++)put(string("s/bad/")+char('a'+i),"x");put("s/good/y","y");NoFolder M(R+"d");PbFileJob j(PbFileJob::COPY,L,&M,false,R);j.add(E(R+"s/bad",true));j.add(E(R+"s/good",true));j.plan(R+"s","/",NULL);j.run(false,NULL);CK("a folder that cannot be made does not end the job",j.done==1&&j.failed==5&&get("d/good/y")=="y");}
 {sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/a.fb2","new");put("d/A.fb2","big");put("d/a.fb2","old");Net M(R+"d");PbFileJob j(PbFileJob::COPY,L,&M,false,R);j.add(E(R+"s/a.fb2",false));j.plan(R+"s","/",NULL);j.run(true,NULL);CK("the very name is replaced, not one in other letters",get("d/a.fb2")=="new"&&get("d/A.fb2")=="big");}
 {struct Stuck:Net{int n;Stuck(const string&r):Net(r),n(0){}bool remove(const string&p,bool d){return !(d&&n++==0)&&Net::remove(p,d);}};sh("rm -rf '"+R+"s' '"+R+"d'; mkdir -p '"+R+"d'");put("s/a.fb2","1");Net N(R+"s");Stuck M(R+"d");PbFileJob j(PbFileJob::COPY,N,&M,false,R);j.add(E("/a.fb2",false));j.plan("/","/",NULL);CK("a check folder that stays is told",!j.leftover.empty());j.run(false,NULL);CK("and goes with the job",j.leftover.empty()&&tree("d")==". ./a.fb2 ");}
 CK("folded names",pbFoldName("ЁЖ Її Ąß ΑΩ.FB2")==pbFoldName("ёж ЇЇ ąß αω.fb2")&&pbFoldName("а")!=pbFoldName("б"));
 printf("%d failed\n",bad);return bad!=0;}
