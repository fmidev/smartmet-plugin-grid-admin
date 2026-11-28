// ======================================================================
/*!
 * \brief SmartMet Admin plugin implementation
 */
// ======================================================================

#include "Plugin.h"
#include <boost/algorithm/string.hpp>
#include <grid-content/contentServer/corba/client/ClientImplementation.h>
#include <grid-content/contentServer/http/client/ClientImplementation.h>
#include <grid-content/contentServer/redis/RedisImplementation.h>
#include <spine/Convenience.h>
#include <spine/SmartMet.h>
#include <macgyver/TimeFormatter.h>
#include <macgyver/AnsiEscapeCodes.h>
#include <macgyver/DateTime.h>
#include <boost/bind/bind.hpp>
#include <engines/grid/Engine.h>
#include <grid-content/contentServer/definition/ServiceInterface.h>
#include <grid-content/contentServer/http/common/RequestMessage.h>
#include <grid-content/contentServer/http/common/ResponseMessage.h>
#include <grid-files/common/Typedefs.h>
#include <macgyver/Exception.h>
#include <spine/HTTP.h>
#include <spine/Reactor.h>
#include <sstream>
#include <iostream>
#include <optional>
#include <utility>
#include "grid-content/contentServer/postgresql/PostgresqlImplementation.h"

namespace ph = boost::placeholders;

namespace SmartMet
{
namespace Plugin
{
namespace GridAdmin
{


// ----------------------------------------------------------------------
/*!
 * \brief Plugin constructor
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Constructor. */

Plugin::Plugin(Spine::Reactor *theReactor, const char *theConfig)
    :  itsModuleName("GridAdmin")
{
  try
  {
    const char *configAttribute[] =
    {
        "smartmet.plugin.grid-admin.content-server.type",
        "smartmet.plugin.grid-admin.content-server.redis.address",
        "smartmet.plugin.grid-admin.content-server.redis.port",
        "smartmet.plugin.grid-admin.content-server.redis.tablePrefix",
        nullptr
    };

    itsReactor = theReactor;
    itsContentServerRedisAddress = "127.0.0.1";
    itsContentServerRedisPort = 6379;
    itsContentServerRedisTablePrefix = "";
    itsContentServerRedisSecondaryAddress = "127.0.0.1";
    itsContentServerRedisSecondaryPort = 0;
    itsContentServerRedisLockEnabled = false;
    itsContentServerRedisPassword = "";
    itsContentServerHttpUrl = "";
    itsContentServerCorbaIor = "";
    // Authentication is off unless enabled in the configuration, so that existing
    // deployments without users and groups files keep working.
    itsAuthenticationRequired = false;
    itsUsersFile = "";
    itsGroupsFile = "";
    itsReadMethodsEnabled = true;
    itsWriteMethodsEnabled = false;

    if (theReactor->getRequiredAPIVersion() != SMARTMET_API_VERSION)
      throw Fmi::Exception(BCP, "GridContent plugin and Server API version mismatch");

    // Register the handler
    if (!theReactor->addContentHandler(this, Spine::Reactor::HandlerOptions("/grid-admin").Private(),
					      boost::bind(&Plugin::callRequestHandler,
							  this, ph::_1, ph::_2, ph::_3)))
      throw Fmi::Exception(BCP, "Failed to register GridContent request handler");

    itsConfigurationFile.readFile(theConfig);

    uint t=0;
    while (configAttribute[t] != nullptr)
    {
      if (!itsConfigurationFile.findAttribute(configAttribute[t]))
      {
        Fmi::Exception exception(BCP, "Missing configuration attribute!");
        exception.addParameter("File",theConfig);
        exception.addParameter("Attribute",configAttribute[t]);
        exception.printError();
      }
      t++;
    }

    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.authenticationRequired", itsAuthenticationRequired);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.readMethodsEnabled", itsReadMethodsEnabled);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.writeMethodsEnabled", itsWriteMethodsEnabled);

    if (!itsAuthenticationRequired)
      std::cout << Spine::log_time_str() << ANSI_FG_RED
                << " WARNING: grid-admin authentication is disabled, the Content Server API is open"
                << ANSI_FG_DEFAULT << std::endl;
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.usersFile", itsUsersFile);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.groupsFile", itsGroupsFile);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.type", itsContentServerType);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.address", itsContentServerRedisAddress);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.port", itsContentServerRedisPort);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.tablePrefix", itsContentServerRedisTablePrefix);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.secondaryAddress", itsContentServerRedisSecondaryAddress);
    // Older configurations may still use the misspelt key that was read before.
    if (!itsConfigurationFile.findAttribute("smartmet.plugin.grid-admin.content-server.redis.secondaryAddress"))
      itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.secondartAddress", itsContentServerRedisSecondaryAddress);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.secondaryPort", itsContentServerRedisSecondaryPort);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.lockEnabled", itsContentServerRedisLockEnabled);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.redis.password", itsContentServerRedisPassword);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.http.url", itsContentServerHttpUrl);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.corba.ior", itsContentServerCorbaIor);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.postgresql.primaryConnectionString", itsPrimaryConnectionString);
    itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.content-server.postgresql.secondaryConnectionString", itsSecondaryConnectionString);

    // The new user interface: its page, files and JSON API are below one URL prefix.
    // The legacy pages and the method= API stay at /grid-admin.

    itsUiUrl = "/grid-console";
    itsUiDirectory = "/usr/share/smartmet/grid-admin";
    itsViewerUrl = "/gui";
    if (itsConfigurationFile.findAttribute("smartmet.plugin.grid-admin.ui.url"))
      itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.ui.url", itsUiUrl);
    if (itsConfigurationFile.findAttribute("smartmet.plugin.grid-admin.ui.directory"))
      itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.ui.directory", itsUiDirectory);
    if (itsConfigurationFile.findAttribute("smartmet.plugin.grid-admin.ui.viewer"))
      itsConfigurationFile.getAttributeValue("smartmet.plugin.grid-admin.ui.viewer", itsViewerUrl);

    if (!itsUiUrl.empty())
    {
      if (itsUiUrl[0] != '/' || itsUiUrl == "/grid-admin" || itsUiUrl.back() == '/')
        throw Fmi::Exception(BCP, "ui.url must start with '/', must not end with '/' and must differ from /grid-admin").addParameter("ui.url", itsUiUrl);

      // Private like /grid-admin: not advertised to the frontends. The login is posted
      // as text/plain.
      if (!theReactor->addContentHandler(this,
                                         Spine::Reactor::HandlerOptions(itsUiUrl)
                                             .Private()
                                             .IsPrefix()
                                             .addSupportedPostContentType("text/plain"),
                                         boost::bind(&Plugin::callRequestHandler,
                                                     this, ph::_1, ph::_2, ph::_3)))
        throw Fmi::Exception(BCP, "Failed to register the grid-admin user interface handler");
    }

  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}





// ----------------------------------------------------------------------
/*!
 * \brief Destructor
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Destructor. */

Plugin::~Plugin() = default;




// ----------------------------------------------------------------------
/*!
 * \brief Initializator, in this case trivial
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Init. */

void Plugin::init()
{
  try
  {
    if (itsContentServerType == "redis")
    {
      auto *redis = new ContentServer::RedisImplementation();
      itsContentServer.reset(redis);
      redis->init(itsContentServerRedisAddress.c_str(),itsContentServerRedisPort,itsContentServerRedisTablePrefix.c_str(),itsContentServerRedisSecondaryAddress.c_str(),itsContentServerRedisSecondaryPort,itsContentServerRedisLockEnabled,false,itsContentServerRedisPassword.c_str());
    }
    else if (itsContentServerType == "postgresql")
    {
      auto* postgres = new ContentServer::PostgresqlImplementation();
      itsContentServer.reset(postgres);
      postgres->init(itsPrimaryConnectionString.c_str(),itsSecondaryConnectionString.c_str(),false);
    }
    else if (itsContentServerType == "corba")
    {
      auto *client = new ContentServer::Corba::ClientImplementation();
      itsContentServer.reset(client);
      client->init(itsContentServerCorbaIor);
    }
    else if (itsContentServerType == "http")
    {
      auto *client = new ContentServer::HTTP::ClientImplementation();
      itsContentServer.reset(client);
      client->init(itsContentServerHttpUrl);
    }
    else
    {
      Fmi::Exception exception(BCP, "Unknown content server type!");
      exception.addParameter("Content server type",itsContentServerType);
      exception.addParameter("Expected","redis, postgresql, corba or http");
      throw exception;
    }

    itsGridEngine = itsReactor->getEngine<Engine::Grid::Engine>("grid", nullptr);
    if (!itsGridEngine)
      throw Fmi::Exception(BCP, "The grid-admin plugin requires the grid engine");

    itsMessageProcessor1.init(itsContentServer.get(),itsReadMethodsEnabled,itsWriteMethodsEnabled);
    itsMessageProcessor2.init(itsGridEngine->getContentServer_sptr().get(),itsReadMethodsEnabled,itsWriteMethodsEnabled);

    itsBrowser.init(itsGridEngine.get(),itsAuthenticationRequired,itsGroupsFile,itsUsersFile);
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}





// ----------------------------------------------------------------------
/*!
 * \brief Shutdown the plugin
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Shutdown. */

void Plugin::shutdown()
{
  try
  {
    std::cout << "  -- Shutdown requested (grid-content)\n";
    if (itsContentServer)
      itsContentServer->shutdown();
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}





/*! \brief GridAdmin: Api request. */

bool Plugin::apiRequest(const Spine::Reactor & /*theReactor*/,const Spine::HTTP::Request &theRequest,Spine::HTTP::Response &theResponse)
{
  try
  {
    T::RequestMessage requestMessage;
    T::ResponseMessage responseMessage;

    size_t sz = theRequest.getContentLength();
    if (sz == 0)
    {
      auto mappi = theRequest.getParameterMap();
      for (auto& it : mappi)
      {
        requestMessage.addLine(it.first.c_str(),it.second.c_str());
        // std::cout << "[" << it->first << "][" << it->second << "]" << std::endl;
      }
    }
    else
    {
      std::string content = theRequest.getContent();
      std::string line;
      for (char ch : content)
      {
        if (ch == '\r'  || ch == '\n')
        {
          if (!line.empty())
          {
            requestMessage.addLine(line.c_str());
            line.clear();
          }
        }
        else
        {
          line += ch;
        }
      }

      if (!line.empty())
        requestMessage.addLine(line.c_str());
    }

    //requestMessage.print(std::cout,0,0);

    auto s = theRequest.getParameter("source");

    if (s && *s == "engine")
      itsMessageProcessor2.processRequest(requestMessage,responseMessage);  // Calling grid engine (=> Cache)
    else
      itsMessageProcessor1.processRequest(requestMessage,responseMessage);  // Calling data storage (=> Redis)
    //responseMessage.print(std::cout,0,0);

    uint lineCount = responseMessage.getLineCount();
    std::ostringstream oss;
    for (uint t=0; t<lineCount; t++)
      oss << responseMessage.getLineByIndex(t) << "\n";

    theResponse.setContent(oss.str());

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}




/*! \brief GridAdmin: Request. */

bool Plugin::request(const Spine::Reactor &theReactor,const Spine::HTTP::Request &theRequest,Spine::HTTP::Response &theResponse)
{
  try
  {

    auto method = theRequest.getParameter("method");
    if (method && *method > " ")
    {
      theResponse.setHeader("Content-Type", "text/plain; charset=UTF-8");
      return apiRequest(theReactor,theRequest,theResponse);
    }

    return itsBrowser.requestHandler(theRequest,theResponse);
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}


// ----------------------------------------------------------------------
/*!
 * \brief Main request handler
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Request handler. */

void Plugin::requestHandler(Spine::Reactor &theReactor,const Spine::HTTP::Request &theRequest,Spine::HTTP::Response &theResponse)
{
  try
  {
    try
    {
      // No CORS header: this is an administrative interface authenticated with a
      // session cookie, and it must not be scriptable from other origins.

      // The new user interface
      const std::string resource = theRequest.getResource();
      if (!itsUiUrl.empty() && resource.compare(0, itsUiUrl.size(), itsUiUrl) == 0 &&
          (resource.size() == itsUiUrl.size() || resource[itsUiUrl.size()] == '/'))
      {
        theResponse.setStatus(ui_request(theRequest, theResponse, resource.substr(itsUiUrl.size())));
        return;
      }

      // Security: the Content Server API (method=) path performs the full, potentially
      // destructive Content Server operations (delete/add producer, file and content
      // registration, ...). When authentication is required it must not be reachable
      // without a valid browser session of a logged-in member of the grid-admin group.
      // Otherwise anyone could wipe the metadata or register attacker-controlled file
      // paths/URLs via an unauthenticated GET request. Gate it here (before request()) so the rejection status is not
      // overwritten by the ok/not_implemented mapping applied to request()'s result.
      auto method = theRequest.getParameter("method");
      if (method && *method > " " && itsAuthenticationRequired &&
          !itsBrowser.isAuthenticated(theRequest))
      {
        theResponse.setStatus(Spine::HTTP::Status::forbidden);
        theResponse.setHeader("Content-Type", "text/plain; charset=UTF-8");
        theResponse.setContent("Authentication as a member of the grid-admin group required\n");
        return;
      }

      const int expires_seconds = 1;
      Fmi::DateTime t_now = Fmi::SecondClock::universal_time();

      bool response = request(theReactor, theRequest, theResponse);
      if (response)
      {
        theResponse.setStatus(Spine::HTTP::Status::ok);
      }
      else
      {
        theResponse.setStatus(Spine::HTTP::Status::not_implemented);
      }

      // Adding response headers

      Fmi::DateTime t_expires = t_now + Fmi::Seconds(expires_seconds);
      std::shared_ptr<Fmi::TimeFormatter> tformat(Fmi::TimeFormatter::create("http"));
      std::string cachecontrol = "no-cache";
      std::string expiration = tformat->format(t_expires);
      std::string modification = tformat->format(t_now);

      theResponse.setHeader("Cache-Control", cachecontrol);
      theResponse.setHeader("Expires", expiration);
      theResponse.setHeader("Last-Modified", modification);
    }
    catch (...)
    {
      // Catching all exceptions

      Fmi::Exception exception(BCP, "Request processing exception!", nullptr);
      exception.addParameter("URI", theRequest.getURI());
      exception.printError();

      theResponse.setStatus(Spine::HTTP::Status::bad_request);

      // Adding the first exception information into the response header

      std::string firstMessage = exception.what();
      boost::algorithm::replace_all(firstMessage, "\n", " ");
      firstMessage = firstMessage.substr(0, 300);
      theResponse.setHeader("X-Content-Error", firstMessage);
    }
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }
}


// ----------------------------------------------------------------------
/*!
 * \brief Return the plugin name
 */
// ----------------------------------------------------------------------

const std::string &Plugin::getPluginName() const
{
  return itsModuleName;
}



// ----------------------------------------------------------------------
/*!
 * \brief Return the required version
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Get required api version. */

int Plugin::getRequiredAPIVersion() const
{
  return SMARTMET_API_VERSION;
}


// ----------------------------------------------------------------------
/*!
 * \brief This is an admin plugin
 */
// ----------------------------------------------------------------------

/*! \brief GridAdmin: Is admin query. */

bool Plugin::isAdminQuery(const Spine::HTTP::Request & /* theRequest */) const
{
  return true;
}

}  // namespace GridAdmin
}  // namespace Plugin
}  // namespace SmartMet


/*
 * Server knows us through the 'SmartMetPlugin' virtual interface, which
 * the 'Plugin' class implements.
 */

extern "C" SmartMetPlugin *create(SmartMet::Spine::Reactor *them, const char *config)
{
  return new SmartMet::Plugin::GridAdmin::Plugin(them, config);
}


extern "C" void destroy(SmartMetPlugin *us)
{
  // This will call 'Plugin::~Plugin()' since the destructor is virtual
  delete us;
}

// ======================================================================
