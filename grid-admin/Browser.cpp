#include "Browser.h"
#include <macgyver/TimeFormatter.h>
#include <macgyver/DateTime.h>
#include <grid-content/userManagement/implementation/ServiceImplementation.h>
#include <openssl/sha.h>
#include <engines/grid/Engine.h>
#include <grid-content/sessionManagement/definition/SessionInfo.h>
#include <grid-content/sessionManagement/implementation/ServiceImplementation.h>
#include <grid-content/userManagement/definition/UserInfo.h>
#include <grid-files/common/GeneralFunctions.h>
#include <grid-files/common/Typedefs.h>
#include <macgyver/Exception.h>
#include <spine/HTTP.h>
#include <random>
#include <cstdint>
#include <vector>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cctype>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <utility>

namespace SmartMet
{

namespace Plugin
{
namespace GridAdmin
{
namespace
{
// page/target are navigation identifiers reflected into the login page's HTML
// attributes, a JavaScript string and a URL. Restrict them to a safe identifier
// character set so request text cannot break out of any of those contexts
// (reflected XSS). Anything else is dropped.
std::string safe_nav_value(const std::string& value)
{
  std::string out;
  out.reserve(value.size());
  for (const char c : value)
  {
    if (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_')
      out += c;
  }
  return out;
}
}  // namespace


/*! \brief GridAdmin: Constructor. */

Browser::Browser()
{
  try
  {
    itsGridEngine = nullptr;
    itsAuthenticationRequired = false;
    itsBrowserSessionId = 0;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}





/*! \brief GridAdmin: Destructor. */

Browser::~Browser() = default;




/*! \brief GridAdmin: Init. */

void Browser::init(Engine::Grid::Engine* theGridEngine,bool authenticationRequired,const std::string& groupsFile,const std::string& usersFile)
{
  try
  {
    itsAuthenticationRequired = authenticationRequired;
    itsGroupsFile = groupsFile;
    itsUsersFile = usersFile;

    itsGridEngine = theGridEngine;

    if (itsAuthenticationRequired)
      UserManagement::localUserManagement.init(groupsFile.c_str(),usersFile.c_str());
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}





/*! \brief GridAdmin: Page engines. */

bool Browser::page_engines(SessionManagement::SessionInfo& session,const Spine::HTTP::Request& /*theRequest*/,Spine::HTTP::Response& theResponse)
{
  try
  {
    std::ostringstream output;

    output << "<HTML>\n";
    output << "<BODY style=\"font-size:12;\">\n";
    output << "<HR>\n";
    output << "<A href=\"grid-admin\">SmartMet Server</A> / ";
    output << "<HR>\n";
    output << "<H2>Engines</H2>\n";
    output << "<HR>\n";
    output << "    <OL>\n";

    if (itsGridEngine && itsGridEngine->isEnabled() && (session.mUserInfo.getUserId() == 0 || session.mUserInfo.hasPermission("grid-content-view")))
    {
      output << "      <LI>";
      output << "        <H4><A href=\"/grid-admin?target=grid-engine&page=start\">Grid Engine</A></H4>";
      itsGridEngine->browserContent(session,output);
      output << "      </LI>";
    }

    output << "    </OL>\n";
    output << "<HR>\n";
    output << "</BODY>\n";
    output << "</HTML>\n";


    theResponse.setContent(output.str());
    theResponse.setHeader("Content-Type", "text/html; charset=UTF-8");

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Page plugins. */

bool Browser::page_plugins(const SessionManagement::SessionInfo& /*session*/,const Spine::HTTP::Request& /*theRequest*/,Spine::HTTP::Response& theResponse)
{
  try
  {
    std::ostringstream output;

    output << "<HTML>\n";
    output << "<BODY style=\"font-size:12;\">\n";
    output << "<HR>\n";
    output << "<A href=\"grid-admin\">SmartMet Server</A> / ";
    output << "<HR>\n";
    output << "<H2>Plugins</H2>\n";
    output << "<HR>\n";
    output << "    <OL>\n";
    output << "      <LI>";
    output << "        <H4>Grid Admin</H4>";
    //output << "        <H4><A href=\"/grid-admin?&target=grid-gui-plugin&page=start\">Grid GUI</A></H4>";
    //itsGridEngine->browserContent(output);
    output << "      </LI>";
    output << "      <LI>";
    output << "        <H4>Grid GUI</H4>";
    //output << "        <H4><A href=\"/grid-admin?&target=grid-gui-plugin&page=start\">Grid GUI</A></H4>";
    //itsGridEngine->browserContent(output);
    output << "      </LI>";
    output << "    </OL>\n";
    output << "<HR>\n";


    output << "</BODY>\n";
    output << "</HTML>\n";


    theResponse.setContent(output.str());
    theResponse.setHeader("Content-Type", "text/html; charset=UTF-8");

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Page software. */

bool Browser::page_software(const SessionManagement::SessionInfo& /*session*/,const Spine::HTTP::Request& /*theRequest*/,Spine::HTTP::Response& theResponse)
{
  try
  {
    std::set<std::string> dirList;

    std::vector<std::pair<std::string,std::string>> fileList1;
    std::vector<std::string> filePatterns1;
    filePatterns1.emplace_back("libsmartmet*");
    getFileList("/usr/lib64",filePatterns1,false,dirList,fileList1);

    std::vector<std::pair<std::string,std::string>> fileList2;
    std::vector<std::string> filePatterns2;
    filePatterns2.emplace_back("*.so");
    getFileList("/usr/share/smartmet/engines",filePatterns2,false,dirList,fileList2);

    std::vector<std::pair<std::string,std::string>> fileList3;
    getFileList("/usr/share/smartmet/plugins",filePatterns2,false,dirList,fileList3);

    std::string fname;
    char tmb[100];


    std::ostringstream output;

    output << "<HTML>\n";
    output << "<BODY style=\"font-size:12;\">\n";
    output << "<HR>\n";
    output << "<A href=\"grid-admin\">SmartMet Server</A> / \n";
    output << "<HR>\n";
    output << "<H2>Software</H2>\n";
    output << "<HR>\n";
    output << "    <OL>\n";
    output << "      <LI>";
    output << "        <H4>Libraries</H4>";

    output << "        <TABLE style=\"font-size:12;\">";
    for (auto& it : fileList1)
    {
      fname = it.first + "/" + it.second;
      time_t modTime= getFileModificationTime(fname.c_str());
      long long sz= getFileSize(fname.c_str());

      struct tm tt{};
      localtime_tz(modTime, &tt, nullptr);
      snprintf(tmb,sizeof(tmb),"%04d-%02d-%02d %02d:%02d:%02d",tt.tm_year + 1900,tt.tm_mon + 1,tt.tm_mday,tt.tm_hour,tt.tm_min,tt.tm_sec);
      output << "        <TR><TD width=\"200\">" << it.second << R"(</TD><TD width="120" align="right">)" << sz << R"(</TD><TD <TD width="120" align="right">)" << tmb << "</TD></TR>\n";
    }
    output << "        </TABLE>";

    output << "      </LI>";
    output << "      <LI>";
    output << "        <H4>Engines</H4>";
    output << "        <TABLE style=\"font-size:12;\">";
    for (auto& it : fileList2)
    {
      fname = it.first + "/" + it.second;
      time_t modTime= getFileModificationTime(fname.c_str());
      long long sz= getFileSize(fname.c_str());

      struct tm tt{};
      localtime_tz(modTime, &tt, nullptr);
      snprintf(tmb,sizeof(tmb),"%04d-%02d-%02d %02d:%02d:%02d",tt.tm_year + 1900,tt.tm_mon + 1,tt.tm_mday,tt.tm_hour,tt.tm_min,tt.tm_sec);
      output << "        <TR><TD width=\"200\">" << it.second << R"(</TD><TD width="120" align="right">)" << sz << R"(</TD><TD <TD width="120" align="right">)" << tmb << "</TD></TR>\n";
    }
    output << "        </TABLE>";
    output << "      </LI>";
    output << "      <LI>";
    output << "        <H4>Plugins</H4>";
    output << "        <TABLE style=\"font-size:12;\">";
    for (auto& it : fileList3)
    {
      fname = it.first + "/" + it.second;
      time_t modTime= getFileModificationTime(fname.c_str());
      long long sz= getFileSize(fname.c_str());

      struct tm tt{};
      localtime_tz(modTime, &tt, nullptr);
      snprintf(tmb,sizeof(tmb),"%04d-%02d-%02d %02d:%02d:%02d",tt.tm_year + 1900,tt.tm_mon + 1,tt.tm_mday,tt.tm_hour,tt.tm_min,tt.tm_sec);
      output << "        <TR><TD width=\"200\">" << it.second << R"(</TD><TD width="120" align="right">)" << sz << R"(</TD><TD <TD width="120" align="right">)" << tmb << "</TD></TR>\n";
    }
    output << "        </TABLE>";
    output << "      </LI>";
    output << "    </OL>\n";
    output << "<HR>\n";


    output << "</BODY>\n";
    output << "</HTML>\n";


    theResponse.setContent(output.str());
    theResponse.setHeader("Content-Type", "text/html; charset=UTF-8");

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




namespace
{
void to_hex_string(uint8_t hash[20], char output[41])
{
  static const char digits[] = "0123456789abcdef";
  for (int i = 0; i < 20; i++)
  {
    output[i*2] = digits[hash[i] >> 4];
    output[i*2 + 1] = digits[hash[i] & 15];
  }
  output[40] = '\0';
}

// Parse the session id from the cookie of the request, 0 if there is none
T::SessionId parse_session_id(const Spine::HTTP::Request& theRequest)
{
  T::SessionId sessionId = 0;
  auto cookie = theRequest.getHeader("Cookie");
  if (!cookie)
    return sessionId;

  std::vector<std::string> list;
  splitString(*cookie,';',list);
  for (auto& it : list)
  {
    std::vector<std::string> p;
    splitString(it,'=',p);
    if (p.size() == 2  &&  strstr(p[0].c_str(),"sessionId") != nullptr)
      sessionId = toUInt64(p[1]);
  }
  return sessionId;
}
}  // namespace



/*! \brief GridAdmin: Count hash. */

void Browser::countHash(const char *key,const char *password,char *hex)
{
  try
  {
    uint klen = strlen(key);
    uint plen = strlen(password);

    std::vector<char> data(plen+klen+5);
    memcpy(data.data(),password,plen);
    memcpy(data.data()+plen,key,klen);

    uint8_t hash[20];

    // The one-shot SHA1() is not deprecated in OpenSSL 3, unlike SHA1_Init & co
    SHA1(reinterpret_cast<const unsigned char*>(data.data()),klen+plen,hash);

    to_hex_string(hash, hex);
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}





/*! \brief GridAdmin: Page login. */

bool Browser::page_login(SessionManagement::SessionInfo& session,const Spine::HTTP::Request& theRequest,Spine::HTTP::Response& theResponse)
{
  try
  {
    std::ostringstream output;
    auto target = theRequest.getParameter("target");
    auto page = theRequest.getParameter("page");

    std::string key = randomKey();
    session.setKey(key.c_str());


    if (!page || *page == "logout")
      page = "start";

    if (!target)
      target = "";

    output << "<HTML>\n";
    output << "<SCRIPT>\n";
    output << "function hash2(s)\n";
    output << "{\n";
    output << "  var key = '" << key << "';\n";
    output << "  var len = key.length;\n";
    output << "  var text = '';\n";
    output << "  for (let i = 0; i < s.length; i++) {\n";
    output << "    var c1 = s.charCodeAt(i);\n";
    output << "    var c2 = key.charCodeAt(i % len);\n";
    output << "    var val = (c1 * c2) % 256;\n";
    output << "    var hexValue = val.toString(16);\n";
    output << "    if (val < 16) text += '0';\n";
    output << "    text += hexValue;\n";
    output << "  } \n";
    output << "  return text;\n";
    output << "}\n";


    output << "function sha1(st) {\n";
    output << "      const msg = new TextEncoder().encode(st);\n";

    output << "      const H = [\n";
    output << "        0x67452301,\n";
    output << "        0xefcdab89,\n";
    output << "        0x98badcfe,\n";
    output << "        0x10325476,\n";
    output << "        0xc3d2e1f0\n";
    output << "      ];\n";

    output << "      const padded = new Uint8Array(((msg.length + 9 + 63) >> 6) << 6);\n";
    output << "      padded.set(msg);\n";
    output << "      padded[msg.length] = 0x80;\n";

    output << "      const bitLen = msg.length * 8;\n";
    output << "      const dv = new DataView(padded.buffer);\n";

    output << "      dv.setUint32(padded.length - 4, bitLen, false);\n";

    output << "      for (let i = 0; i < padded.length; i += 64) {\n";
    output << "        const w = new Uint32Array(80);\n";

    output << "        for (let j = 0; j < 16; j++) {\n";
    output << "          w[j] = dv.getUint32(i + j * 4, false);\n";
    output << "        }\n";

    output << "        for (let j = 16; j < 80; j++) {\n";
    output << "          w[j] = ((w[j-3] ^ w[j-8] ^ w[j-14] ^ w[j-16]) << 1 | (w[j-3] ^ w[j-8] ^ w[j-14] ^ w[j-16]) >>> 31) >>> 0;\n";
    output << "        }\n";

    output << "        let [a,b,c,d,e] = H;\n";

    output << "        for (let j = 0; j < 80; j++) {\n";
    output << "          let f, k;\n";

    output << "          if (j < 20) {\n";
    output << "            f = (b & c) | (~b & d);\n";
    output << "            k = 0x5a827999;\n";
    output << "          } else if (j < 40) {\n";
    output << "            f = b ^ c ^ d;\n";
    output << "            k = 0x6ed9eba1;\n";
    output << "          } else if (j < 60) {\n";
    output << "            f = (b & c) | (b & d) | (c & d);\n";
    output << "            k = 0x8f1bbcdc;\n";
    output << "          } else {\n";
    output << "            f = b ^ c ^ d;\n";
    output << "            k = 0xca62c1d6;\n";
    output << "          }\n";

    output << "          const temp = (((a << 5) | (a >>> 27)) + f + e + k + w[j]) >>> 0;\n";
    output << "          e = d;\n";
    output << "          d = c;\n";
    output << "          c = ((b << 30) | (b >>> 2)) >>> 0;\n";
    output << "          b = a;\n";
    output << "          a = temp;\n";
    output << "        }\n";

    output << "        H[0] = (H[0] + a) >>> 0;\n";
    output << "        H[1] = (H[1] + b) >>> 0;\n";
    output << "        H[2] = (H[2] + c) >>> 0;\n";
    output << "        H[3] = (H[3] + d) >>> 0;\n";
    output << "        H[4] = (H[4] + e) >>> 0;\n";
    output << "      }\n";

    output << "      return H.map(x => x.toString(16).padStart(8, \"0\")).join(\"\");\n";
    output << "    }\n";

    // The challenge response is computed from the password hash, so that the
    // server does not need to store the password itself
    output << "function hash(str) {\n";
    output << "  return sha1(str + \"" << key << "\");\n";
    output << "}\n";




    output << "function getPage(obj,frm,url)\n";
    output << "{\n";
    output << "  frm.location.href=url;\n";
    output << "}\n";

    output << "function login(obj,frm,url)\n";
    output << "{\n";
    output << "  var xhr = new XMLHttpRequest();\n";
    output << "  xhr.open(\"POST\", url);\n";
    output << "  xhr.setRequestHeader(\"Authorization\", \"Grid-Admin\");\n";
    output << "  xhr.setRequestHeader(\"Content-Type\", \"application/x-www-form-urlencoded\");\n";

    output << "  xhr.onreadystatechange = function ()\n";
    output << "  {\n";
    output << "    if (xhr.readyState === 4)\n";
    output << "    {\n";
    output << "      console.log(xhr.status, xhr.responseText);\n";
    output << "      if (xhr.status === 200) {;\n";
    output << "         getPage(obj,frm,url);\n";
    output << "      }\n";
    output << "    }\n";
    output << "  };\n";
    output << "  var user = document.getElementById('username').value;\n";
    output << "  var pw = document.getElementById('password').value;\n";
    output << "  var p = sha1(user + \":\" + pw);\n";
    output << "  var data = user + \":\" + hash(p+p+p);\n";
    output << "  console.log(\"Sending:\", data);\n";
    output << "  xhr.send(data);";
    output << "}\n";

    output << "</SCRIPT>\n";
    output << "<BODY style=\"font-size:12;\">\n";
    output << "<HR>\n";
    output << "<H2>SmartMet Server</H2>\n";
    output << "<HR>\n";
    output << "<H2>Login</H2>\n";
    output << "<TABLE border=\"1\" width=\"400\" style=\"font-size:12;\">\n";
    output << "<TR><TD width=\"140\" bgColor=\"#D0D0D0\">Username</TD><TD><INPUT style=\"width:100%;\"  type=\"text\" id=\"username\" value=\"\"></TD></TR>\n";
    output << R"(<TR><TD width="140" bgColor="#D0D0D0">Password</TD><TD><INPUT style="width:100%;"  type="password" id="password" value="" onkeydown="if (event.key == 'Enter'){login(this,parent,'/grid-admin?page=)"+ safe_nav_value(*page) + "&target=" + safe_nav_value(*target) + "');}else{}\"></TD></TR>\n";
    output << "</TABLE>\n";

    std::string bg = "#C0C0C0";
    output << "<HR>\n";
    output << "<TABLE style=\"font-size:12;\">\n";
    output << "<TR>\n";
    output << R"(<TD width="150" height="25" align="center" style="background:)"+bg+";\" onmouseout=\"this.style='background:"+bg+R"(;'" onmouseover="this.style='background:#0000FF; color:#FFFFFF';" onClick="login(this,parent,'/grid-admin?page=)"+ safe_nav_value(*page) + "&target=" + safe_nav_value(*target) + "');\" >Login</TD>\n";
    output << "</TR>\n";
    output << "</TABLE>\n";

    output << "</BODY>\n";
    output << "</HTML>\n";


    theResponse.setContent(output.str());
    theResponse.setHeader("Content-Type", "text/html; charset=UTF-8");

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}



/*! \brief GridAdmin: Page start. */

bool Browser::page_start(SessionManagement::SessionInfo& session,const Spine::HTTP::Request& /*theRequest*/,Spine::HTTP::Response& theResponse)
{
  try
  {
    std::ostringstream output;

    output << "<HTML>\n";
    if (itsAuthenticationRequired)
    {
      output << "<SCRIPT>\n";
      output << "function getPage(obj,frm,url)\n";
      output << "{\n";
      output << "  frm.location.href=url;\n";
      output << "}\n";
      output << "</SCRIPT>\n";
    }

    output << "<BODY style=\"font-size:12;\">\n";
    output << "<HR>\n";
    output << "<H2>SmartMet Server</H2>\n";
    output << "<HR>\n";
    output << "<OL>\n";
    output << "  <LI>";
    output << "    <H4><A href=\"/grid-admin?&page=engines\">Engines</A></H4>";
    output << "    <OL>\n";

    if (itsGridEngine && itsGridEngine->isEnabled() && (session.mUserInfo.getUserId() == 0 || session.mUserInfo.hasPermission("grid-content-view")))
    {
      output << "      <LI>";
      output << "        <H4><A href=\"/grid-admin?&target=grid-engine&page=start\">Grid Engine</A></H4>";
      itsGridEngine->browserContent(session,output);
      output << "      </LI>";
    }

    output << "    </OL>\n";
    output << "  </LI>";
    output << "  <LI>";
    output << "    <H4><A href=\"/grid-admin?&page=plugins\">Plugins</A></H4>";
    output << "    <OL>\n";
    output << "      <LI>";
    output << "        <H4>Grid Admin</H4>";
    //output << "        <H4><A href=\"/grid-admin?&target=grid-gui-plugin&page=start\">Grid GUI</A></H4>";
    //itsGridEngine->browserContent(output);
    output << "      </LI>";
    output << "      <LI>";
    output << "        <H4>Grid GUI</H4>";
    //output << "        <H4><A href=\"/grid-admin?&target=grid-gui-plugin&page=start\">Grid GUI</A></H4>";
    //itsGridEngine->browserContent(output);
    output << "      </LI>";
    output << "    </OL>\n";
    output << "  </LI>";

    output << "  <LI>";
    output << "    <H4><A href=\"/grid-admin?&page=software\">Software</A></H4>";
    output << "  </LI>";
    output << "</OL>\n";
    output << "<HR>\n";

    if (itsAuthenticationRequired)
      output << "<TABLE style=\"font-size:12;\"><TR><TD width=\"150\" height=\"25\" align=\"center\" style=\"background:#C0C0C0;\" onmouseout=\"this.style='background:#C0C0C0;'\" onmouseover=\"this.style='background:#0000FF; color:#FFFFFF';\" onClick=\"getPage(this,parent,'/grid-admin?page=logout');\">Logout</TD></TR></TABLE>\n";

    output << "</BODY>\n";
    output << "</HTML>\n";


    theResponse.setContent(output.str());
    theResponse.setHeader("Content-Type", "text/html; charset=UTF-8");

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Check whether the request carries a valid, logged-in session.
 *
 *  Mirrors the session validation performed by requestHandler(): the session id is
 *  taken from the "sessionId" cookie, the session must exist, its client IP must
 *  match, it must not have expired, and it must carry a logged-in member of the
 *  grid-admin group.  Used to gate the Content Server API (method=)
 *  path so that it cannot be called without authentication when authentication is
 *  required.  When authentication is not required this always returns true. */

bool Browser::isAuthenticated(const Spine::HTTP::Request& theRequest) const
{
  try
  {
    if (!itsAuthenticationRequired)
      return true;

    // Fetching the cookie that contains the session information.
    T::SessionId sessionId = parse_session_id(theRequest);

    if (sessionId == 0)
      return false;

    SessionManagement::SessionInfo sessionInfo;
    if (SessionManagement::localSessionManagement.getSessionInfo(itsBrowserSessionId,sessionId,sessionInfo) != 0)
      return false;  // Unknown session id.

    // The session must be bound to the same client IP.
    if (theRequest.getClientIP() != sessionInfo.getAddress())
      return false;

    // The session must not have expired.
    time_t currentTime = time(nullptr);
    if (currentTime > sessionInfo.getExpirationTime())
    {
      SessionManagement::localSessionManagement.deleteSession(itsBrowserSessionId,sessionId);
      return false;
    }

    // The session must carry a logged-in member of the grid-admin group.
    if (sessionInfo.mUserInfo.getUserId() == 0 || !sessionInfo.mUserInfo.isUserGroupMember("grid-admin"))
      return false;

    // Valid, authenticated session. Refreshing the last access time.
    SessionManagement::localSessionManagement.updateSessionAccessTime(itsBrowserSessionId,sessionId);
    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: A random alphanumeric key for the login challenge. */

std::string Browser::randomKey()
{
  try
  {
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dist;

    uint64_t kk[3];
    for (unsigned long & t : kk)
      t = dist(gen);

    auto *k = (uchar*)kk;
    std::string key;
    for (uint t=0; t<20; t++)
    {
      char ch = (char)(32 + (k[t] % 96));
      if (isalnum(ch))
        key += ch;
    }
    return key;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Sends the session id to the client as a cookie.
 *
 *  Path=/ makes the same session valid both in /grid-admin and in the new user
 *  interface, whose requests are below its own URL (/grid-console/api/...). */

void Browser::setSessionCookie(Spine::HTTP::Response& theResponse,T::SessionId sessionId)
{
  try
  {
    std::shared_ptr<Fmi::TimeFormatter> tformat(Fmi::TimeFormatter::create("http"));
    Fmi::DateTime t_now = Fmi::SecondClock::universal_time();
    Fmi::DateTime t_expires = t_now + Fmi::Seconds(3600);
    std::string expiration = tformat->format(t_expires);
    // HttpOnly: not readable by scripts (e.g. via an XSS in another plugin on the same
    // origin). SameSite=Strict: not sent with cross-site requests (CSRF of API methods).
    theResponse.setHeader("Set-Cookie","sessionId=" + std::to_string(sessionId) + "; expires=" + expiration + "; Path=/; HttpOnly; SameSite=Strict");
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Whether the user must log in. */

bool Browser::authenticationRequired() const
{
  return itsAuthenticationRequired;
}




/*! \brief GridAdmin: Opens the session of a request of the new user interface.
 *
 *  The session of the cookie is used if it is valid, otherwise a new session is
 *  created. The cookie is sent with every response so that the session does not
 *  expire while the page is used. */

T::SessionId Browser::openSession(const Spine::HTTP::Request& theRequest,Spine::HTTP::Response& theResponse,SessionManagement::SessionInfo& sessionInfo)
{
  try
  {
    sessionInfo.setSessionId(0);
    T::SessionId sessionId = parse_session_id(theRequest);

    if (sessionId != 0)
      sessionId = validateSession(theRequest,sessionId,sessionInfo);

    if (sessionId == 0)
    {
      SessionManagement::localSessionManagement.createSession(itsBrowserSessionId,sessionInfo);
      sessionInfo.setAddress(theRequest.getClientIP().c_str());
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      sessionId = sessionInfo.getSessionId();
    }

    if (sessionId > 0)
      setSessionCookie(theResponse,sessionId);

    return sessionId;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: A new login challenge key for the session. */

std::string Browser::newLoginKey(SessionManagement::SessionInfo& sessionInfo)
{
  try
  {
    std::string key = randomKey();
    sessionInfo.setKey(key.c_str());
    SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
    return key;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Logs the user in with "username:hash" in the request content.
 *
 *  The challenge key is used only once: it is replaced after every attempt, so that
 *  a captured answer cannot be sent again. */

bool Browser::login(const Spine::HTTP::Request& theRequest,SessionManagement::SessionInfo& sessionInfo)
{
  try
  {
    if (!itsAuthenticationRequired)
      return true;

    std::string key = sessionInfo.getKey();
    if (!key.empty() && sessionInfo.mUserInfo.getUserId() == 0)
      authenticateUser(theRequest,sessionInfo);

    std::string newKey = randomKey();
    sessionInfo.setKey(newKey.c_str());
    SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);

    return sessionInfo.mUserInfo.getUserId() != 0;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Ends the session and starts a new one without a user. */

void Browser::logout(const Spine::HTTP::Request& theRequest,Spine::HTTP::Response& theResponse,SessionManagement::SessionInfo& sessionInfo)
{
  try
  {
    SessionManagement::localSessionManagement.deleteSession(itsBrowserSessionId,sessionInfo.getSessionId());
    SessionManagement::SessionInfo newSessionInfo;
    sessionInfo = newSessionInfo;
    SessionManagement::localSessionManagement.createSession(itsBrowserSessionId,sessionInfo);
    sessionInfo.setAddress(theRequest.getClientIP().c_str());
    SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
    setSessionCookie(theResponse,sessionInfo.getSessionId());
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Whether the session may view the grid engine information. Without
 *  authentication everybody may, as in the legacy pages. */

bool Browser::canView(SessionManagement::SessionInfo& sessionInfo) const
{
  try
  {
    if (!itsAuthenticationRequired)
      return true;

    if (sessionInfo.mUserInfo.getUserId() == 0)
      return false;

    return sessionInfo.mUserInfo.hasPermission("grid-content-view");
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Whether the session belongs to a logged-in member of the grid-admin
 *  group. Only they may modify the content information or control the logs in /grid-console,
 *  and only when authentication is required, as in the grid engine browser. */

bool Browser::isAdministrator(SessionManagement::SessionInfo& sessionInfo) const
{
  try
  {
    if (!itsAuthenticationRequired || sessionInfo.mUserInfo.getUserId() == 0)
      return false;

    return sessionInfo.mUserInfo.isUserGroupMember("grid-admin");
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Validate the session of the request. Returns 0 if the session is not valid. */

T::SessionId Browser::validateSession(const Spine::HTTP::Request& theRequest,T::SessionId sessionId,SessionManagement::SessionInfo& sessionInfo)
{
  try
  {
    // Fetching session information according to the sessionId.

    time_t currentTime = time(nullptr);
    if (SessionManagement::localSessionManagement.getSessionInfo(itsBrowserSessionId,sessionId,sessionInfo) != 0)
      return 0;  // Unknown session id.

    if (theRequest.getClientIP() != sessionInfo.getAddress())
      return 0;

    if (currentTime > sessionInfo.getExpirationTime())
    {
      // The session is old. Removing the session.
      SessionManagement::localSessionManagement.deleteSession(itsBrowserSessionId,sessionId);
      return 0;
    }

    // The session is valid. Updating the last access time.
    SessionManagement::localSessionManagement.updateSessionAccessTime(itsBrowserSessionId,sessionId);
    return sessionId;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Authenticate the user with the username and password hash in the request content. */

void Browser::authenticateUser(const Spine::HTTP::Request& theRequest,SessionManagement::SessionInfo& sessionInfo)
{
  try
  {
    // Parsing the usename and password
    std::vector<std::string> list;
    splitString(theRequest.getContent(),':',list);
    if (list.size() != 2)
      return;

    // Searching user according to the username.
    UserManagement::UserInfo user;
    if (UserManagement::localUserManagement.getUserInfoByUsername(itsBrowserSessionId,list[0].c_str(),user) != 0)
      return;

    // Checking the password

    // The users file may store the password as "sha1:" followed by the
    // hex SHA-1 of "username:password", or (deprecated) in plain text.
    // The browser sends SHA-1(h+h+h+key) where h is that hex hash.

    const std::string stored = user.getPassword();
    std::string pwHash;
    if (stored.rfind("sha1:",0) == 0)
    {
      pwHash = stored.substr(5);
      for (auto& ch : pwHash)
        ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    }
    else
    {
      char plainHash[41];
      countHash("",(list[0] + ":" + stored).c_str(),plainHash);
      pwHash = plainHash;
    }

    char hash[41];
    std::string pwStr = pwHash + pwHash + pwHash;
    countHash(sessionInfo.getKey(),pwStr.c_str(),hash);

    //printf("HASH [%s][%s]][%s][%s]\n",hash,list[1].c_str(),sessionInfo.getKey(),pw);

    if (strcmp(hash,list[1].c_str()) == 0)
    {
      sessionInfo.mUserInfo = user;
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
    }
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Request handler. */

bool Browser::requestHandler(const Spine::HTTP::Request& theRequest,Spine::HTTP::Response& theResponse)
{
  try
  {
    SessionManagement::SessionInfo sessionInfo;
    sessionInfo.setSessionId(0);

    // Fetching the cookie that contains session information.
    T::SessionId sessionId = parse_session_id(theRequest);

    if (sessionId != 0)
      sessionId = validateSession(theRequest,sessionId,sessionInfo);

    if (sessionId == 0)
    {
      // Creating new session
      SessionManagement::localSessionManagement.createSession(itsBrowserSessionId,sessionInfo);
      sessionInfo.setAddress(theRequest.getClientIP().c_str());
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      sessionId = sessionInfo.getSessionId();
    }

     //sessionInfo.print(std::cout,0,0);
     //std::cout << theRequest.getContent() << "\n";

    if (itsAuthenticationRequired && sessionInfo.mUserInfo.getUserId() == 0)
      authenticateUser(theRequest,sessionInfo);

    auto page = theRequest.getParameter("page");

    if (itsAuthenticationRequired && page && *page == "logout")
    {
      if (SessionManagement::localSessionManagement.getSessionInfo(itsBrowserSessionId,sessionId,sessionInfo) == 0)
      {
        SessionManagement::localSessionManagement.deleteSession(itsBrowserSessionId,sessionId);
        SessionManagement::SessionInfo newSessionInfo;
        sessionInfo = newSessionInfo;
        sessionInfo.setAddress(theRequest.getClientIP().c_str());
        SessionManagement::localSessionManagement.createSession(itsBrowserSessionId,sessionInfo);
        sessionId = sessionInfo.getSessionId();
      }
    }

    if (sessionId > 0)
      setSessionCookie(theResponse,sessionId);

    bool res = false;
    if (itsAuthenticationRequired && sessionInfo.mUserInfo.getUserId() == 0)
    {
      res = page_login(sessionInfo,theRequest,theResponse);
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      return res;
    }


    auto v = theRequest.getParameter("target");
    if (v)
      sessionInfo.setAttribute("grid-admin","target",v->c_str());

    v = theRequest.getParameter("page");
    if (v)
      sessionInfo.setAttribute("grid-admin","page",v->c_str());

    std::string target;
    sessionInfo.getAttribute("grid-admin","target",target);


    if (target == "grid-engine" && itsGridEngine  &&  (sessionInfo.mUserInfo.getUserId() == 0 || sessionInfo.mUserInfo.hasPermission("grid-content-view")))
    {
      res = itsGridEngine->browserRequest(sessionInfo,theRequest,theResponse);
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      return res;
    }


    if (!page || *page == "start")
    {
      res = page_start(sessionInfo,theRequest,theResponse);
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      return res;
    }

    if (*page == "engines")
    {
      res = page_engines(sessionInfo,theRequest,theResponse);
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      return res;
    }

    if (*page == "plugins")
    {
      res = page_plugins(sessionInfo,theRequest,theResponse);
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      return res;
    }

    if (*page == "software")
    {
      res = page_software(sessionInfo,theRequest,theResponse);
      SessionManagement::localSessionManagement.updateSessionInfo(itsBrowserSessionId,sessionInfo);
      return res;
    }

    std::ostringstream output;

    output << "<HTML>\n";
    output << "<BODY style=\"font-size:12;\">\n";

    output << "Unknown page : " << safe_nav_value(*page) << "\n";
    output << "</BODY>\n";
    output << "</HTML>\n";


    theResponse.setContent(output.str());
    theResponse.setHeader("Content-Type", "text/html; charset=UTF-8");

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}



}  // namespace GridAdmin
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
