#pragma once
#include <string>
#include <algorithm>
inline std::string dataIso(std::string d) {
 if(d.size()==10 && d[2]=='/' && d[5]=='/') d=d.substr(6,4)+"-"+d.substr(3,2)+"-"+d.substr(0,2);
 if(d.size()!=10 || d[4]!='-' || d[7]!='-') return {};
 for(size_t i=0;i<d.size();++i) if(i!=4 && i!=7 && (d[i]<'0'||d[i]>'9')) return {};
 int y=std::stoi(d.substr(0,4)),m=std::stoi(d.substr(5,2)),day=std::stoi(d.substr(8,2));
 if(y<1||m<1||m>12) return {}; int md[]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(m==2&&y%4==0&&(y%100!=0||y%400==0)) md[1]=29;
 return day>=1&&day<=md[m-1]?d:std::string{};
}
