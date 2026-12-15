#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>
#include <nlohmann/json.hpp>
using namespace std;
using J=nlohmann::json;

struct V {
    double x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    V cross(V b)const{
        return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};
    }
    V unit()const{return *this*(1/max(1e-14,sqrt(dot(*this))));}
};
V direction(const J& a){
    V v{a.at(0),a.at(1),a.at(2)};
    if(v.dot(v)<1e-12) throw runtime_error("Zero direction");
    return v.unit();
}
struct Mesh {
    vector<V> p,n;
    vector<array<int,3>> faces;
    void add(int a,int b,int c){
        if(min({a,b,c})<0)return;
        faces.push_back({a,b,c});
        V t=(p[b]-p[a]).cross(p[c]-p[a]).unit();
        for(int i:{a,b,c})n[i]=n[i]+t;
    }
};
Mesh load(string file){
    ifstream in(file,ios::binary);
    auto read=[&](){
        double d;
        if(!in.read((char*)&d,8)||!isfinite(d))
            throw runtime_error("Invalid DAT");
        return d;
    };
    double h=read(),w=read();
    if(h<2||w<2||h*w>2e7||floor(h)!=h||floor(w)!=w)
        throw runtime_error("Invalid dimensions");
    vector<int> id(h*w,-1);
    Mesh m;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        double d=read();
        if(d==0)continue;
        id[y*w+x]=int(m.p.size());
        m.p.push_back({double(x),-double(y),-d});
    }
    m.n.resize(m.p.size());
    for(int y=1;y<h;y++)for(int x=1;x<w;x++){
        int i=y*w+x,a=id[i-w-1],b=id[i-w],c=id[i],d=id[i-1];
        if(a>=0&&c>=0){
            m.add(a,d,c); m.add(a,c,b);
        }else{
            m.add(a,d,b); m.add(d,c,b);
        }
    }
    if(m.faces.empty())throw runtime_error("Empty mesh");
    for(V& v:m.n)v=v.unit();
    cout<<w<<" x "<<h<<", vertices "<<m.p.size()
        <<", faces "<<m.faces.size()<<endl;
    return m;
}
void save(const Mesh& m,const J& o){
    string f=o.at("format");
    if(f!="obj"&&f!="ply"&&f!="stl")
        throw runtime_error("Unknown mesh format");
    ofstream s(o.at("file_name").get<string>());
    s.precision(15);
    auto xyz=[&](V v){s<<v.x<<" "<<v.y<<" "<<v.z<<"\n";};
    if(f=="ply")
        s<<"ply\nformat ascii 1.0\nelement vertex "<<m.p.size()
         <<"\nproperty double x\nproperty double y\nproperty double z"
         <<"\nelement face "<<m.faces.size()
         <<"\nproperty list uchar int vertex_indices\nend_header\n";
    if(f=="stl")s<<"solid map\n";
    else for(V v:m.p){
        if(f=="obj")s<<"v ";
        xyz(v);
    }
    for(auto [i,j,k]:m.faces){
        if(f=="stl"){
            V a=m.p[i],b=m.p[j],c=m.p[k];
            s<<"facet normal ";xyz((b-a).cross(c-a).unit());
            s<<"outer loop\n";
            for(V v:{a,b,c}){s<<"vertex ";xyz(v);}
            s<<"endloop\nendfacet\n";
        }else{
            int t=f=="obj";
            s<<(t?"f ":"3 ")<<i+t<<" "<<j+t<<" "<<k+t<<"\n";
        }
    }
    if(f=="stl")s<<"endsolid map\n";
    if(!s.flush())throw runtime_error("Mesh write failed");
}
struct Light {
    V l,v;
    string name;
    double ka,kd,ks,power,r,f0,intensity;
    double shade(V n)const{
        V h=(l+v).unit();
        double a=n.dot(l),b=n.dot(v),c=max(0.,n.dot(h));
        if(a<=0||b<=0)return ka;
        double spec=0;
        if(name=="blinn")spec=ks*pow(c,power);
        if(name=="cook"){
            double q=r*r;
            double D=q/(acos(-1.)*pow(1+(q-1)*c*c,2));
            double F=f0+(1-f0)*pow(1-max(0.,v.dot(h)),5);
            auto g=[&](double x){
                return 2*x/(x+sqrt(q+(1-q)*x*x));
            };
            spec=ks*D*F*g(a)*g(b)/(4*a*b);
        }
        return ka+intensity*a*(kd+spec);
    }
};
void bmp(string file,int n,const vector<double>& pixels){
    ofstream s(file,ios::binary);
    auto put=[&](int x,int count=4){
        while(count--){s.put(char(x&255));x>>=8;}
    };
    int stride=(3*n+3)/4*4;
    s<<"BM";put(54+stride*n);put(0);put(54);put(40);
    put(n);put(n);put(1,2);put(24,2);put(0);put(stride*n);
    for(int i=0;i<4;i++)put(0);
    for(int y=0;y<n;y++){
        for(int x=0;x<n;x++){
            double t=clamp(pixels[y*n+x],0.,1.);
            for(int k:{245,195,115})s.put(char(int(k*t+.5)));
        }
        put(0,stride-3*n);
    }
    if(!s.flush())throw runtime_error("BMP write failed");
}
void render(const Mesh& m,Light light,const J& o){
    int n=o.at("size");
    if(n<2||n>8192)throw runtime_error("Invalid resolution");
    V v=light.v,up=abs(v.y)<.99?V{0,1,0}:V{0,0,1};
    V u=up.cross(v).unit(),w=v.cross(u);
    vector<V> p;
    double x0=1e30,x1=-1e30,y0=x0,y1=x1;
    for(V a:m.p){
        double x=u.dot(a),y=w.dot(a);
        p.push_back({x,y,v.dot(a)});
        x0=min(x0,x);x1=max(x1,x);
        y0=min(y0,y);y1=max(y1,y);
    }
    double scale=.92*(n-1)/max(x1-x0,y1-y0);
    for(V& a:p){
        a.x=(a.x-(x0+x1)/2)*scale+(n-1)*.5;
        a.y=(a.y-(y0+y1)/2)*scale+(n-1)*.5;
    }
    vector<double> z(n*n,-1e30),color(n*n);
    for(auto [i,j,k]:m.faces){
        V a=p[i],b=p[j],c=p[k],e=b-a,f=c-a;
        double det=e.cross(f).z;
        if(abs(det)<1e-12)continue;
        int left=ceil(min({a.x,b.x,c.x}));
        int low=ceil(min({a.y,b.y,c.y}));
        for(int y=low;y<=max({a.y,b.y,c.y});y++)
        for(int x=left;x<=max({a.x,b.x,c.x});x++){
            V d{ x-a.x,y-a.y,0 };
            double t=d.cross(f).z/det,s=e.cross(d).z/det;
            double r=1-t-s;
            if(min({r,t,s})< -1e-9)continue;
            double depth=a.z*r+b.z*t+c.z*s;
            int idx=y*n+x;
            if(depth<=z[idx])continue;
            z[idx]=depth;
            V normal=m.n[i]*r+m.n[j]*t+m.n[k]*s;
            color[idx]=light.shade(normal.unit());
        }
    }
    bmp(o.at("image"),n,color);
}
int main(int argc,char** argv)try{
    ifstream in(argc>1?argv[1]:"config.json");
    J j=J::parse(in),r=j.at("reflection_model");
    J l=j.at("light"),o=j.at("output");
    Light light{direction(l.at("direction")),
        direction(j.at("camera").at("direction")),
        r.at("name"),r.at("ambient"),r.at("diffuse"),
        r.at("specular"),r.at("power"),r.at("roughness"),
        r.at("F0"),l.at("intensity")};
    if(light.name!="lambert"&&light.name!="blinn"&&
       light.name!="cook")throw runtime_error("Unknown model");
    if(light.r<=0||light.r>1)throw runtime_error("Roughness");
    Mesh m=load(j.at("input").at("file_name"));
    save(m,o);
    render(m,light,o);
    return 0;
}catch(const exception& e){
    cerr<<e.what()<<endl;
    return 1;
}
