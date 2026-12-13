#pragma once

#include <string>

namespace scwx
{
namespace util
{

/**
 * Strip the credentials and parameters from a URL before it reaches a log.
 *
 * Tile providers put their API token in the query string (MapTiler, Mapbox)
 * and placefile/bookmark URLs can carry signed parameters or embedded
 * userinfo. Logging the raw URL writes those secrets into the diagnostic log,
 * which users routinely attach to bug reports.
 *
 * Removes: userinfo (between the scheme and the first '@') and everything from
 * the first '?' or '#'. The result is still useful for diagnosis because the
 * scheme, host and path are preserved.
 */
inline std::string RedactUrl(const std::string& url)
{
   std::string result {url};

   const auto        schemeEnd = result.find("://");
   const std::size_t authorityStart =
      schemeEnd == std::string::npos ? 0 : schemeEnd + 3;

   const auto pathStart = result.find('/', authorityStart);
   const auto userInfo  = result.find('@', authorityStart);

   if (userInfo != std::string::npos &&
       (pathStart == std::string::npos || userInfo < pathStart))
   {
      result.erase(authorityStart, userInfo - authorityStart + 1);
   }

   const auto parameters = result.find_first_of("?#");
   if (parameters != std::string::npos)
   {
      result.erase(parameters);
   }

   return result;
}

} // namespace util
} // namespace scwx
