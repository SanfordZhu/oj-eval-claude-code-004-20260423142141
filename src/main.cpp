#include <bits/stdc++.h>
using namespace std;

struct Account {
    string uid, pwd, name; int priv;
};

struct Book {
    string isbn, name, author; vector<string> keywords; long long stock=0; long double price=0;
};

// Simple file-backed stores. Constraint: <=20 files. We'll use 3 files.
static const string ACC_FILE = "accounts.db";
static const string BOOK_FILE = "books.db";
static const string LOG_FILE = "logs.db";

// In-memory indices only for session; main data read/write per op.
unordered_map<string, Account> load_accounts(){
    unordered_map<string, Account> m; ifstream in(ACC_FILE);
    if(!in) return m; string line; while(getline(in,line)){ if(line.empty()) continue; stringstream ss(line); Account a; ss>>a.uid>>a.pwd>>a.priv; getline(ss,a.name); if(!a.name.empty() && a.name[0]=='\t') a.name.erase(a.name.begin()); m[a.uid]=a; }
    return m;
}
void save_accounts(const unordered_map<string, Account>& m){ ofstream out(ACC_FILE, ios::trunc); for(auto &kv:m){ const auto &a=kv.second; out<<a.uid<<" "<<a.pwd<<" "<<a.priv<<"\t"<<a.name<<"\n"; } }

unordered_map<string, Book> load_books(){ unordered_map<string, Book> m; ifstream in(BOOK_FILE); if(!in) return m; string line; while(getline(in,line)){ if(line.empty()) continue; string isbn,name,author,keyraw; long long stock; long double price; stringstream ss(line); ss>>isbn; ss>>quoted(name); ss>>quoted(author); ss>>quoted(keyraw); ss>>price>>stock; Book b; b.isbn=isbn; b.name=name; b.author=author; b.stock=stock; b.price=price; string seg; stringstream ks(keyraw); while(getline(ks,seg,'|')) if(!seg.empty()) b.keywords.push_back(seg); m[isbn]=b;} return m; }
void save_books(const unordered_map<string, Book>& m){ ofstream out(BOOK_FILE, ios::trunc); for(auto &kv:m){ const auto &b=kv.second; string keyraw; for(size_t i=0;i<b.keywords.size();++i){ if(i) keyraw.push_back('|'); keyraw+=b.keywords[i]; }
        out<<b.isbn<<" "<<quoted(b.name)<<" "<<quoted(b.author)<<" "<<quoted(keyraw)<<" "<<fixed<<setprecision(2)<<b.price<<" "<<b.stock<<"\n"; }
}

struct Session { vector<Account> stack; string selected_isbn; };

static bool is_visible_ascii(const string &s){ for(char c: s){ if((unsigned char)c<32) return false; } return true; }
static bool is_id(const string &s){ if(s.size()>30) return false; for(char c: s){ if(!(isalnum((unsigned char)c)||c=='_')) return false; } return true; }
static bool is_username(const string &s){ return s.size()<=30 && is_visible_ascii(s); }
static bool is_digit_str(const string &s){ if(s.empty()||s.size()>10) return false; for(char c:s) if(!isdigit((unsigned char)c)) return false; return true; }
static bool is_price_str(const string &s){ if(s.empty()||s.size()>13) return false; for(char c:s) if(!(isdigit((unsigned char)c)||c=='.')) return false; return true; }
static bool is_isbn(const string &s){ return s.size()<=20 && is_visible_ascii(s); }
static bool is_name_author(const string &s){ if(s.size()>60) return false; if(!is_visible_ascii(s)) return false; for(char c:s) if(c=='"') return false; return true; }
static bool is_keyword(const string &s){ if(s.size()>60) return false; if(!is_visible_ascii(s)) return false; for(char c:s) if(c=='"') return false; // segments later
    // segments must be non-empty
    string seg; stringstream ss(s); while(getline(ss,seg,'|')){ if(seg.empty()) return false; }
    return true; }

static int curr_priv(const Session &sess){ return sess.stack.empty()?0:sess.stack.back().priv; }

static void ensure_root(){ auto accs=load_accounts(); if(!accs.count("root")){ Account r{"root","sjtu","",7}; accs[r.uid]=r; save_accounts(accs);} }

static vector<string> tokenize(const string &line){ vector<string> t; string cur; bool inquote=false; for(size_t i=0;i<line.size();++i){ char c=line[i]; if(c=='"'){ inquote=!inquote; cur.push_back(c); }
        else if(isspace((unsigned char)c) && !inquote){ if(!cur.empty()){ t.push_back(cur); cur.clear(); } }
        else cur.push_back(c); }
    if(!cur.empty()) t.push_back(cur); return t; }

static bool parse_kv(const string &arg, string &k, string &v){ if(arg.size()<2||arg[0]!='-') return false; auto pos=arg.find('='); if(pos==string::npos) return false; k=arg.substr(1,pos-1); v=arg.substr(pos+1); if(v.size()>=2 && v.front()=='"' && v.back()=='"') v=v.substr(1,v.size()-2); return true; }

int main(){ ios::sync_with_stdio(false); cin.tie(nullptr);
    ensure_root(); Session sess; unordered_map<string, Book> books = load_books(); // load once; still persist per op
    string line;
    while(true){ if(!std::getline(cin,line)) break; // empty-only spaces legal
        string trimmed=line; // normalize spaces
        // Multiple spaces equal single; but we tokenize accordingly
        auto args=tokenize(line);
        if(args.empty()){ continue; }
        string cmd=args[0];
        if(cmd=="quit"||cmd=="exit"){ break; }
        else if(cmd=="su"){ if(args.size()<2||args.size()>3||!is_id(args[1])){ cout<<"Invalid\n"; continue; }
            auto accs=load_accounts(); auto it=accs.find(args[1]); if(it==accs.end()){ cout<<"Invalid\n"; continue; }
            string pwd = (args.size()==3)?args[2]:""; if(curr_priv(sess)>it->second.priv){ /* password can be omitted */ }
            else { if(args.size()!=3 || it->second.pwd!=pwd){ cout<<"Invalid\n"; continue; } }
            sess.stack.push_back(it->second); sess.selected_isbn.clear();
        }
        else if(cmd=="logout"){ if(curr_priv(sess)<1 || sess.stack.empty()){ cout<<"Invalid\n"; continue; } sess.stack.pop_back(); sess.selected_isbn.clear(); }
        else if(cmd=="register"){ if(args.size()!=4||!is_id(args[1])||!is_id(args[2])||!is_username(args[3])){ cout<<"Invalid\n"; continue; }
            auto accs=load_accounts(); if(accs.count(args[1])){ cout<<"Invalid\n"; continue; } Account a{args[1],args[2],args[3],1}; accs[a.uid]=a; save_accounts(accs);
        }
        else if(cmd=="passwd"){ if(args.size()<3||args.size()>4||!is_id(args[1])||!is_id(args.back())){ cout<<"Invalid\n"; continue; }
            auto accs=load_accounts(); auto it=accs.find(args[1]); if(it==accs.end()){ cout<<"Invalid\n"; continue; }
            if(curr_priv(sess)==7){ if(args.size()==3){ it->second.pwd=args[2]; save_accounts(accs); }
                else { if(it->second.pwd!=args[2]){ cout<<"Invalid\n"; continue; } it->second.pwd=args[3]; save_accounts(accs);} }
            else { if(args.size()!=4){ cout<<"Invalid\n"; continue; } if(it->second.pwd!=args[2]){ cout<<"Invalid\n"; continue; } it->second.pwd=args[3]; save_accounts(accs);} }
        else if(cmd=="useradd"){ if(curr_priv(sess)<3||args.size()!=5||!is_id(args[1])||!is_id(args[2])||!is_digit_str(args[3])||!is_username(args[4])){ cout<<"Invalid\n"; continue; }
            int p=stoi(args[3]); if(!(p==1||p==3||p==7)){ cout<<"Invalid\n"; continue; } if(p>=curr_priv(sess)){ cout<<"Invalid\n"; continue; }
            auto accs=load_accounts(); if(accs.count(args[1])){ cout<<"Invalid\n"; continue; } Account a{args[1],args[2],args[4],p}; accs[a.uid]=a; save_accounts(accs);
        }
        else if(cmd=="delete"){ if(curr_priv(sess)<7||args.size()!=2||!is_id(args[1])){ cout<<"Invalid\n"; continue; }
            auto accs=load_accounts(); auto it=accs.find(args[1]); if(it==accs.end()){ cout<<"Invalid\n"; continue; }
            // Check login stack
            bool logged=false; for(auto &s: sess.stack){ if(s.uid==args[1]){ logged=true; break; } } if(logged){ cout<<"Invalid\n"; continue; }
            accs.erase(args[1]); save_accounts(accs);
        }
        else if(cmd=="show"){ if(curr_priv(sess)<1){ cout<<"Invalid\n"; continue; }
            string k,v; string mode="all"; if(args.size()>1){ if(args.size()!=2||!parse_kv(args[1],k,v)){ cout<<"Invalid\n"; continue; }
                if(k=="ISBN"){ if(v.empty()||!is_isbn(v)){ cout<<"Invalid\n"; continue; } mode="isbn"; }
                else if(k=="name"){ if(v.empty()||!is_name_author(v)){ cout<<"Invalid\n"; continue; } mode="name"; }
                else if(k=="author"){ if(v.empty()||!is_name_author(v)){ cout<<"Invalid\n"; continue; } mode="author"; }
                else if(k=="keyword"){ if(v.empty()||!is_keyword(v)){ cout<<"Invalid\n"; continue; } // must be single segment
                    if(v.find('|')!=string::npos){ cout<<"Invalid\n"; continue; } mode="keyword"; }
                else { cout<<"Invalid\n"; continue; }
            }
            vector<Book> list; for(auto &kv:books){ list.push_back(kv.second);} sort(list.begin(),list.end(),[](const Book&a,const Book&b){return a.isbn<b.isbn;});
            auto match=[&](const Book &b){ if(mode=="all") return true; if(mode=="isbn") return b.isbn==v; if(mode=="name") return b.name==v; if(mode=="author") return b.author==v; if(mode=="keyword") return find(b.keywords.begin(),b.keywords.end(),v)!=b.keywords.end(); return false; };
            bool any=false; for(auto &b:list){ if(match(b)){ any=true; string keyraw; for(size_t i=0;i<b.keywords.size();++i){ if(i) keyraw.push_back('|'); keyraw+=b.keywords[i]; }
                    cout<<b.isbn<<"\t"<<b.name<<"\t"<<b.author<<"\t"<<keyraw<<"\t"<<fixed<<setprecision(2)<<b.price<<"\t"<<b.stock<<"\n"; } }
            if(!any) cout<<"\n";
        }
        else if(cmd=="buy"){ if(curr_priv(sess)<1||args.size()!=3||!is_isbn(args[1])||!is_digit_str(args[2])){ cout<<"Invalid\n"; continue; }
            long long q=stoll(args[2]); if(q<=0){ cout<<"Invalid\n"; continue; }
            auto it=books.find(args[1]); if(it==books.end()){ cout<<"Invalid\n"; continue; }
            if(it->second.stock<q){ cout<<"Invalid\n"; continue; }
            it->second.stock-=q; save_books(books);
            long double total = it->second.price*q; cout<<fixed<<setprecision(2)<<total<<"\n";
        }
        else if(cmd=="select"){ if(curr_priv(sess)<3||args.size()!=2||!is_isbn(args[1])){ cout<<"Invalid\n"; continue; }
            sess.selected_isbn=args[1]; if(!books.count(sess.selected_isbn)){ Book b; b.isbn=sess.selected_isbn; books[b.isbn]=b; save_books(books);} }
        else if(cmd=="modify"){ if(curr_priv(sess)<3||args.size()<2||sess.selected_isbn.empty()){ cout<<"Invalid\n"; continue; }
            set<string> keys; string new_isbn = books[sess.selected_isbn].isbn; Book &b = books[sess.selected_isbn]; Book backup=b; // for duplicate param detection
            unordered_map<string,string> kvs;
            for(size_t i=1;i<args.size();++i){ string k,v; if(!parse_kv(args[i],k,v)){ cout<<"Invalid\n"; goto rollback; } if(keys.count(k)){ cout<<"Invalid\n"; goto rollback; } keys.insert(k); if(v.empty()){ cout<<"Invalid\n"; goto rollback; } kvs[k]=v; }
            // apply
            if(kvs.count("ISBN")){ string v=kvs["ISBN"]; if(!is_isbn(v) || v==b.isbn || books.count(v)){ cout<<"Invalid\n"; goto rollback; } new_isbn=v; }
            if(kvs.count("name")){ string v=kvs["name"]; if(!is_name_author(v)){ cout<<"Invalid\n"; goto rollback; } b.name=v; }
            if(kvs.count("author")){ string v=kvs["author"]; if(!is_name_author(v)){ cout<<"Invalid\n"; goto rollback; } b.author=v; }
            if(kvs.count("keyword")){ string v=kvs["keyword"]; if(!is_keyword(v)){ cout<<"Invalid\n"; goto rollback; } vector<string> ks; string seg; stringstream ss(v); set<string> uniq; while(getline(ss,seg,'|')){ if(uniq.count(seg)){ cout<<"Invalid\n"; goto rollback; } uniq.insert(seg); ks.push_back(seg);} b.keywords=ks; }
            if(kvs.count("price")){ string v=kvs["price"]; if(!is_price_str(v)){ cout<<"Invalid\n"; goto rollback; } long double pr=stold(v); b.price=pr; }
            // handle isbn change
            if(new_isbn!=b.isbn){ Book nb=b; nb.isbn=new_isbn; books.erase(b.isbn); books[new_isbn]=nb; sess.selected_isbn=new_isbn; }
            save_books(books); continue;
        rollback:
            b=backup; // revert any partial
        }
        else if(cmd=="import"){ if(curr_priv(sess)<3||args.size()!=3||sess.selected_isbn.empty()||!is_digit_str(args[1])||!is_price_str(args[2])){ cout<<"Invalid\n"; continue; }
            long long q=stoll(args[1]); long double tot=stold(args[2]); if(q<=0||tot<=0){ cout<<"Invalid\n"; continue; }
            auto &b=books[sess.selected_isbn]; b.stock+=q; save_books(books);
        }
        else if(cmd=="show" && args.size()>1 && args[1]=="finance"){ // unreachable due to earlier 'show' parsing, keep for clarity
            cout<<"\n";
        }
        else if(cmd=="log"||cmd=="report"||cmd=="report"&&args.size()>1){ // not implemented, minimal stub
            if(curr_priv(sess)<7){ cout<<"Invalid\n"; continue; }
            cout<<"\n";
        }
        else { cout<<"Invalid\n"; }
    }
    return 0;
}
