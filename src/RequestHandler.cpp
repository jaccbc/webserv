/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   RequestHandler.cpp                                 :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/01/04 18:14:39 by joandre-          #+#    #+#             */
/*   Updated: 2026/02/10 15:39:46 by vamachad         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/RequestHandler.hpp"
#include "../includes/Cgi.hpp"

// public getter to return the HttpRequest_t const&
HttpRequest_t const& RequestHandler::getRequest() const { return request; }

// public getter to return the string response
std::string const& RequestHandler::getResponse() const { return response; }

// gets the Cgi pointer
Cgi* RequestHandler::useCgi() { return cgi; }

// gets the file path string of a stream
std::string const& RequestHandler::getStreamFilePath() const { return streamFilePath; }

// gets the size of the streamed file
std::streamoff RequestHandler:: getStreamFileSize() const { return streamFileSize; }

// private helper function to search the key name value in the HeaderPair
std::vector<RequestHandler::HeaderPair>::iterator
RequestHandler::findHeader(std::string const& name) {
  for (std::vector<HeaderPair>::iterator it = headers.begin(); it != headers.end(); ++it) {
    if (it->first == name) return it;
  }
  return headers.end();
}

// public setter – overwrites std::pair if already present, otherwise appends to the back
void RequestHandler::addHeader(std::string const& name, std::string const& value) {
  std::vector<HeaderPair>::iterator it = findHeader(name);
  if (it != headers.end())
    it->second = value;
  else
    headers.push_back(HeaderPair(name, value));
}

// public setter for the status_code and reason for it
void RequestHandler::setStatus(int code, std::string const& s) {
  status_code = code;
  reason = s;
}

// pubic setter for the body
void RequestHandler::setBody(std::string const& payload, bool addLen) {
  body = payload;
  std::ostringstream num;
  num << body.size();
  if (addLen) addHeader("Content-Length", num.str());
}

// public setter from responses
void RequestHandler::setResponse(int code, std::string const& reason, std::string const& payload) {
  setStatus(code, reason);
  setBody(payload);
}

// private method to build up responses
void RequestHandler::buildResponse() {
  std::ostringstream res;
  res << "HTTP/1.1 " << status_code << ' ' << reason << "\r\n";
  // headers
  for (std::vector<HeaderPair>::const_iterator it = headers.begin();
    it != headers.end(); ++it) {
    res << it->first << ": " << it->second << "\r\n";
  }
  // seperator + body if any
  res << "\r\n" << body;
  response = res.str();
}

// helper function for ctor to verify the allowed HTTP methods
// if the container config is empty defaults to true since at this stage of
// the validation process, it already passed through AllowedMethods enum verification on HttpRequest_t
static bool isMethodAllowed(std::vector<std::string> const& methods, const httpMethod request_method) {
  if (request_method == UNKNOWN || request_method == INCOMPLETE) return false;
  if (methods.empty()) return true;
  std::string const& method = HttpParser::getMethodName(request_method);
  for (std::vector<std::string>::const_iterator it = methods.begin();
    it != methods.end(); ++it) {
    if (*it == method) return true;
  }
  return false;
}

// helper function for ctor verify the max body size
// if there's no valid client_max_body_size, defaults to macro BODY_MAX [HttpRequest.hpp]
static bool isBodySize(std::string::size_type request_body_size, long client_max_body_size) {
  size_t sizeMax = BODY_MAX;
  if (client_max_body_size > 0)
    sizeMax = static_cast<std::size_t>(client_max_body_size);
  return request_body_size <= sizeMax;
}

// helper function for ctor to know which type of file is being requested
// based on the static const struct with 2 pairs (extension and type of file)
static std::string mimeTypeFromPath(const std::string& path) {
  static const struct { const char* ext; const char* type; } table[] = {
    {".html", "text/html"},
    {".htm", "text/html"},
    {".txt", "text/plain"},
    {".css", "text/css"},
    {".js", "application/javascript"},
    {".json", "application/json"},
    {".png", "image/png"},
    {".jpg", "image/jpeg"},
    {".jpeg", "image/jpeg"},
    {".gif", "image/gif"},
    {".svg", "image/svg+xml"},
    {".ico", "image/x-icon"},
    {NULL, NULL}
  };
  std::size_t dot = path.rfind('.');
  if (dot == std::string::npos) return "application/octet-stream";
  std::string ext = path.substr(dot);
  for (int i = 0; table[i].ext; ++i)
    if (ext == table[i].ext) return table[i].type;
  return "application/octet-stream";
}

// verify the existance of the file in the system
static bool fileExists(std::string const& fullPath) {
  struct stat st;
  return (stat(fullPath.c_str(), &st) == 0) && S_ISREG(st.st_mode);
}

// verify if the given path is a directory
static bool isDirectory(std::string const& fullPath) {
  struct stat st;
  return (stat(fullPath.c_str(), &st) == 0) && S_ISDIR(st.st_mode);
}


// returns the requested file and returns its content as a string
static std::string readFileIntoString(std::string const& fullPath, std::size_t maxSize = BODY_MAX) {
  struct stat st;
  if (stat(fullPath.c_str(), &st) != 0)
    throw std::runtime_error("cannot stat file");
  std::size_t fileSize = static_cast<std::size_t>(st.st_size);
  if (fileSize > maxSize)
    throw std::runtime_error("file too large");
  std::ifstream srcFile(fullPath.c_str(), std::ios::in | std::ios::binary);
  if (!srcFile)
    throw std::runtime_error("cannot open file");
  std::string content;
  content.resize(fileSize);
  if (fileSize > 0)
    srcFile.read(&content[0], fileSize);
  return content;
}

// ------------------------------------------------------------
// Helpers for serverError()
// ------------------------------------------------------------
static std::string joinPath(const std::string& a, const std::string& b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;

    bool aSlash = (a[a.size() - 1] == '/');
    bool bSlash = (b[0] == '/');

    if (aSlash && bSlash)
        return a + b.substr(1);
    if (!aSlash && !bSlash)
        return a + "/" + b;
    return a + b;
}

static std::string pickErrorPageBody(int code, const ServerConfig* cfg)
{
    // 1) Configured error page (server-wide)
    if (cfg) {
        std::map<int, std::string>::const_iterator it =
            cfg->error_pages.find(code);

        if (it != cfg->error_pages.end()) {
            std::string fullPath = joinPath(cfg->root, it->second);
            if (fileExists(fullPath)) {
                return readFileIntoString(fullPath);
            }
        }
    }

    // 2) Project default error page (with hardcoded fallback)
    std::ostringstream path;
    path << "www/default_error_pages/" << code << ".html";
    try {
      return readFileIntoString(path.str());
    }
    catch (...) {
      // Fallback hardcoded error page if file read fails
      std::ostringstream html;
      html << "<!DOCTYPE html><html><head><title>Error " << code << "</title></head>"
         << "<body><h1>Error " << code << "</h1><p>An error occurred.</p></body></html>";
      return html.str();
    }
}

// ------------------------------------------------------------
// Static error response builder
// ------------------------------------------------------------

std::string RequestHandler::serverError(int code, const ServerConfig* cfg, bool keepAlive, bool hasBody, const std::string& reason)
{
    std::string body;
    if (hasBody)
      body = pickErrorPageBody(code, cfg);
    std::size_t len = hasBody ? body.size() : 0;
    std::ostringstream response;
    response << "HTTP/1.1 " << code << ' ' << reason << "\r\n"
             << "Content-Type: text/html; charset=utf-8\r\n"
             << "Content-Length: " << len << "\r\n"
             << "Connection: " << (keepAlive ? "keep-alive" : "close") << "\r\n"
             << "\r\n";
    if (hasBody)
      response << body;

    return response.str();
}

// static helper to generate a list of files and directories (autoindex on)
static std::string generateDirectoryListing(std::string const& dirPath, std::string const& uriPrefix) {
  DIR* dp = opendir(dirPath.c_str());
  if (!dp) return "Cannot open directory";
  std::ostringstream outfileStream;
  outfileStream << "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Index of "
        << uriPrefix << "</title></head><body>";
  outfileStream << "<h1>Index of " << uriPrefix << "</h1><hr><pre>";
  struct dirent* de;
  while ((de = readdir(dp)) != NULL) {
    std::string name = de->d_name;
    if (name == "." || name == "..") continue;
    std::string display = name;
    std::string link = uriPrefix;
    std::string::size_type len = link.size();
    (len == std::string::npos) ? len = 0 : --len;
    if (link[len] != '/') link += '/';
    link += name;
    // Append '/' for sub‑directories
    std::string full = dirPath + "/" + name;
    if (isDirectory(full))
      display += '/';
    outfileStream << "<a href=\"" << link << "\">" << display << "</a>\n";
  }
  closedir(dp);
  outfileStream << "</pre><hr></body></html>";
  return outfileStream.str();
}

static std::string fileSize(std::string const& fullPath)
{
    struct stat st;
    std::ostringstream oss;
    std::size_t sz;

    if (stat(fullPath.c_str(), &st) != 0)
      throw (std::runtime_error("Cannot stat file"));

    sz = static_cast<std::size_t>(st.st_size);
    oss << sz;
    return (oss.str());
}

// decodes the url so to identify the "real" name of the file to be deleted
static std::string urlDecode(const std::string& in) {
  std::string out;
  std::size_t i;

  out.reserve(in.size());
  i = 0;
  while (i < in.size()) {
    char c = in[i];
    if (c == '+')
      out.push_back(' ');
    else if (c == '%' && i + 2 < in.size()) {
      int hi = HttpParser::hexValue(in[i + 1]);
      int lo = HttpParser::hexValue(in[i + 2]);
      if (hi >= 0 && lo >= 0) {
        out.push_back(static_cast<char>((hi << 4) | lo));
        i += 2;
      } else {
        out.push_back(c);
      }
    } else
      out.push_back(c);
    i++;
  }
  return out;
}

// private method responsible for the GET request
void RequestHandler::handleGet(std::string const& effectiveRoot, std::string const& effectiveIndex, const int effectiveAutoIdx)
{
  // resolve the absolute filesystem path
  std::string fsPath = urlDecode((srvCfg.root != effectiveRoot ? srvCfg.root : "") + effectiveRoot + "/" + effectiveIndex);
  // erase the query string if present
  std::size_t qmPos = fsPath.find('?');
  if (qmPos != std::string::npos) fsPath.erase(qmPos);
  if (fsPath.find("./") == 0) fsPath.erase(0, std::strlen("./"));
  // check if the file is a directory
  if (isDirectory(fsPath)) {
    if (localCfg && !localCfg->index.empty()) {
      std::string idxPath = fsPath + std::string(!fsPath.empty() && fsPath[fsPath.size()-1] != '/' ? "/" : "") + localCfg->index;
      if (fileExists(idxPath)) {
        setStatus(200, "OK");
        addHeader("Content-Type", mimeTypeFromPath(idxPath));
        addHeader("Content-Length", fileSize(idxPath));
        // set the file to be streamed
        struct stat st;
        stat(idxPath.c_str(), &st);
        streamFileSize = st.st_size;
        streamFilePath = idxPath;
        return;
      }
      else {
        response = serverError(404, &srvCfg, request.connect, true, "Not Found");
        return;
      }
    }
    // if autoindex is enabled, generates a listing
    if (effectiveAutoIdx == 1) {
      std::string listing = generateDirectoryListing(fsPath, request.uri);
      setResponse(200, "OK", listing);
      addHeader("Content-Type", "text/html; charset=utf-8");
      return;
    }
    response = serverError(403, &srvCfg, request.connect, true, "Forbidden");
    return;
  }
  if (!fileExists(fsPath)) {
    response = serverError(404, &srvCfg, request.connect, true, "Not Found");
    return;
  }
  setStatus(200, "OK");
  addHeader("Content-Type", mimeTypeFromPath(fsPath));
  addHeader("Content-Length", fileSize(fsPath));
  // set the file to be streamed
  struct stat st;
  stat(fsPath.c_str(), &st);
  streamFileSize = st.st_size;
  streamFilePath = fsPath;
}

// creates the folder if necessary and saves the file
static void saveFile(std::ifstream& inStream, std::streampos startPos, std::streamoff length,
  std::string const& folder, std::string const& filename) {
  // if directory does not exist try to create it (mode 0755)
  if (!fileExists(folder.c_str())) mkdir(folder.c_str(), 0755);
  std::string fullPath = joinPath(folder, filename);
  std::ofstream outFile(fullPath.c_str(), std::ios::binary);
  if (!outFile)
    throw std::runtime_error("Unable to open file for writing: " + fullPath);
  // clear any EOF/error flags on the input stream and jump to the payload start
  inStream.clear();
  inStream.seekg(startPos, std::ios::beg);
  const std::streamsize BUFFER_SIZE = 8192;
  std::vector<char> buffer(BUFFER_SIZE);
  std::streamoff bytesRemaining = length;
  // loop and copy chunks until exactly 'length' bytes were written 
  while (bytesRemaining > 0) {
    // read size (either a full buffer, or the exact remainder)
    std::streamsize bytesToRead = (bytesRemaining < BUFFER_SIZE) ? static_cast<std::streamsize>(bytesRemaining) : BUFFER_SIZE;
    inStream.read(&buffer[0], bytesToRead);
    std::streamsize bytesRead = inStream.gcount(); 
    if (bytesRead == 0) {
      break;
    }    
    // write chunk to disk
    outFile.write(&buffer[0], bytesRead);
    if (!outFile)
      throw std::runtime_error("Error writing to output file during chunk copy: " + fullPath);
    bytesRemaining -= bytesRead;
  }   
  outFile.close();
}

// for now simply appends the filename to the file in the uploads folder
static void addToIndex(std::string const& folder, std::string const& filename) {
  std::string idxPath = joinPath(folder, "index.txt");
  if (!fileExists(idxPath.c_str())) {
    std::ofstream indexFile(idxPath.c_str(), std::ios::out);
    if (!indexFile)
    throw std::runtime_error("Cannot create index file: " + idxPath);
  }
  // attempts to find string path in the index file
  std::ifstream in(idxPath.c_str(), std::ios::in);
  if (!in)
    throw std::runtime_error("Cannot open index file: " + idxPath);
  std::string line;
  while (std::getline(in, line)) {
    if (line == filename) return;
  }
  std::ofstream out(idxPath.c_str(), std::ios::out | std::ios::app);
  if (!out)
    throw std::runtime_error("Cannot open index file: " + idxPath);
  out << filename << "\n";
  out.close();
}


// private method responsible for the POST request
// just handles uploads of multipart/form-data (files)
void RequestHandler::handlePost(std::string const& effectiveRoot, std::string const& effectiveIndex) {
  // only handles for "content-type: multipart/form-data"
  if ((localCfg && !localCfg->upload_to.empty())) {
    std::multimap<std::string, std::string>::const_iterator it = request.headers.find("content-type");
    if (it == request.headers.end() || it->second.find("multipart/form-data") == std::string::npos) {
      response = serverError(400, &srvCfg, request.connect, true, "Bad Request - Expected multipart/form data");
      return;
    }
    // extracts boundary string from header: unique string that separates each part of the payload
    std::string boundary;
    std::string::size_type pos = it->second.find("boundary=");
    if (pos != std::string::npos)
      boundary = it->second.substr(pos + std::strlen("boundary="));
    if (boundary.empty()) {
      response = serverError(400, &srvCfg, request.connect, true, "Bad Request - Missing boundary");
      return;
    }
    // determines where to store the file from upload_to variable LocationConfig else /root/uploads
    std::string uploadDir = srvCfg.root + (localCfg && !localCfg->upload_to.empty() ?
                          localCfg->root + localCfg->upload_to : joinPath(effectiveRoot, "uploads"));
    if (uploadDir.find("./") == 0) uploadDir.erase(0, std::strlen("./"));
    try {
      // opens the body file
      std::ifstream bodyStream(request.bodyFile.c_str(), std::ios::in | std::ios::binary);
      if (!bodyStream)
        throw std::runtime_error(strerror(errno));
      std::string headerPart;
      char c = 0;
      // search for the "\r\n\r\n" delimiter
      while (bodyStream.get(c)) {
        headerPart += c;
        std::string::size_type len = headerPart.size();
        if (len >= 4
          && headerPart[len - 4] == '\r' && headerPart[len - 3] == '\n'
          && headerPart[len - 2] == '\r' && headerPart[len - 1] == '\n') {
          break;
        }
        if (len > 8192) break;
      }
      // get the filename="name"
      std::string filename;
      std::string::size_type fnPos = headerPart.find("filename=\"");
      if (fnPos != std::string::npos) {
        fnPos += std::strlen("filename=\"");
        std::string::size_type fnEnd = headerPart.find('"', fnPos);
        if (fnEnd != std::string::npos) {
          filename = headerPart.substr(fnPos, fnEnd - fnPos);
        }
      }
      // find the starting postion of the file
      std::streampos payloadStart = bodyStream.tellg();
      // jump to the end of the file to find the closing boundary
      bodyStream.seekg(0, std::ios::end);
      std::streamoff fileSize = bodyStream.tellg();
      // read only the last 256 bytes to find the closing boundary
      std::streamoff readSize = (fileSize > 256) ? 256 : fileSize;
      bodyStream.seekg(fileSize - readSize, std::ios::beg);
      std::vector<char> tailBuf(readSize);
      bodyStream.read(&tailBuf[0], readSize);
      std::string tailStr(&tailBuf[0], readSize);
      // find where the file data ends
      std::string endMarker = "\r\n--" + boundary;
      std::string::size_type endMarkerPos = tailStr.rfind(endMarker);
      if (endMarkerPos == std::string::npos) {
        // fallback in case of weird formatting
        endMarkerPos = tailStr.rfind("--" + boundary);
      }
      std::streamoff payloadLen = 0;
      if (endMarkerPos != std::string::npos) {
        std::streamoff absoluteEndPos = (fileSize - readSize) + endMarkerPos;
        payloadLen = absoluteEndPos - payloadStart;
      }
      saveFile(bodyStream, payloadStart, payloadLen, uploadDir, filename);
      addToIndex(uploadDir, filename);
    }
    catch (std::exception const& e) {
      response = serverError(500, &srvCfg, request.connect, true, std::string("Internal Server Error – ") + e.what());
      return;
    }
    std::string filePath = srvCfg.root + effectiveRoot + "/" + effectiveIndex;

    if (!fileExists(filePath)) {
      setStatus(204, "No Content");
      addHeader("Content-Length", "0");
      return;
    }
    setResponse(200, "OK", readFileIntoString(filePath));
    addHeader("Content-Type", "text/html; charset=utf-8");
    return;
  }
  setStatus(200, "OK");
  addHeader("Content-Type", "text/plain; charset=utf-8");
  addHeader("Content-Length", "0");
  return;
}

// searches for the target in the path + /index.txt file and take it out of the list
// ends by removing the file if (del == true) an entry was found
static void eraseLinesEqualTo(std::string const& path, std::string const& target) {
 std::string filePath = path + "/index.txt";
  std::ifstream inFile(filePath.c_str(), std::ios::in | std::ios::binary);
  if (!inFile) {
    throw std::runtime_error("Cannot open input file: " + filePath);
  }
  std::ostringstream outBuffer;
  std::string line;
  while (std::getline(inFile, line)) {
    if (line == target) {
      continue ;
    }
    outBuffer << line << '\n';
  }
  if (inFile.bad())
    throw std::runtime_error("Failure reading file: " + filePath);
  inFile.close();
  std::ofstream outFile(filePath.c_str(), std::ios::out | std::ios::trunc | std::ios::binary);
  if (!outFile)
    throw std::runtime_error("Cannot open output file: " + filePath);
  outFile << outBuffer.str();
  if (!outFile)
    throw std::runtime_error("Failure writing to file: " + filePath);
  outFile.close();
}

// private method responsible for the DELETE request
void RequestHandler::handleDelete(std::string const& effectiveRoot) {
  // finds query string in the URI request
  std::string::size_type qmPos = request.uri.find("/delete?file=");
  if (qmPos == std::string::npos) {
    response = serverError(400, &srvCfg, request.connect, true, "Bad Request");
    return;
  }
  // determines where to store file else defaults to rootdir/uploads
  std::string uploadDir = srvCfg.root + effectiveRoot + (localCfg && !localCfg->upload_to.empty() ? localCfg->upload_to : "");
  // eliminates possible further queries from the URI
  std::string fileQuery = request.uri.substr(qmPos + std::strlen("/delete?file="));
  qmPos = fileQuery.find('&');
  if (qmPos != std::string::npos) fileQuery.erase(qmPos);
  
  std::string fileName = urlDecode(fileQuery);
  if (fileName.empty()
    || fileName.find('/') != std::string::npos
    || fileName.find('\\') != std::string::npos
    || fileName.find("..") != std::string::npos) {
    response = serverError(400, &srvCfg, request.connect, true, "Bad Request");
    return;
  }

  std::string fullPath = uploadDir + "/" + fileName;

  // missing file => 404
  if (!fileExists(fullPath)) {
    response = serverError(404, &srvCfg, request.connect, true, "Not Found");
    return;
  }

  // delete from disk
  if (std::remove(fullPath.c_str()) != 0) {
    if (errno == EACCES || errno == EPERM)
      response = serverError(403, &srvCfg, request.connect, true, "Forbidden");
    else
      response = serverError(500, &srvCfg, request.connect, true, "Internal Server Error");
    return;
  }

  // performs operation on uploads/index.txt
  eraseLinesEqualTo(uploadDir, fileName);

  std::string indexPath = srvCfg.root + effectiveRoot + "/"
    + (localCfg && !localCfg->index.empty() ? localCfg->index : srvCfg.index);

  if (!fileExists(indexPath)) {
  	setResponse(204, "No Content", "");
  	return;
  }
  // sets the response as the index file
  setResponse(200, "OK", readFileIntoString(indexPath));
  addHeader("Content-Type", "text/html; charset=utf-8");
}

void RequestHandler::handleHead(std::string const& effectiveRoot, std::string const& effectiveIndex, const int effectiveAutoIdx)
{
  // resolve the absolute filesystem path
  std::string fsPath = effectiveRoot + request.uri;
  // erase the query string if present
  std::size_t qmPos = fsPath.find('?');
  if (qmPos != std::string::npos) 
    fsPath.erase(qmPos);
  if (fsPath.find("./") == 0)
    fsPath.erase(0, std::strlen("./"));
  if (isDirectory(fsPath)) {
      // if autoindex is enabled, generates a listing
      if (effectiveAutoIdx == 1) {
        std::ostringstream oss;
        std::string listing = generateDirectoryListing(fsPath, request.uri);
        setStatus(200, "OK");
        addHeader("Content-Type", "text/html; charset=utf-8");
        oss << listing.size();
        addHeader("Content-Length", oss.str());
        body.clear();
        return;
      }
       // otherwise try to serve the default index file
      if (!effectiveIndex.empty()) {
        std::string indexPath = fsPath;
        std::string::size_type len = indexPath.size();
        (len == std::string::npos) ? len = 0 : --len;
        if (indexPath[len] != '/' && effectiveIndex[0] != '/') indexPath += '/';
        indexPath += effectiveIndex;
        if (fileExists(indexPath)) {
          setStatus(200, "OK");
          addHeader("Content-Type", mimeTypeFromPath(indexPath));
          addHeader("Content-Length", fileSize(indexPath));
          body.clear();
          return;
        }
      }
      response = serverError(403, &srvCfg, request.connect, false, "Forbidden");
      return;
  }
  if (!fileExists(fsPath)) {
    response = serverError(404, &srvCfg, request.connect, false, "Not Found");
    return;
  }
  setStatus(200, "OK");
  addHeader("Content-Type", mimeTypeFromPath(fsPath));
  addHeader("Content-Length", fileSize(fsPath));
  body.clear();
  return;
}

// check if it is a CGI request
// by searching for allowed cgi extensions in local configurations
bool RequestHandler::isCgiRequest() const {
  // no local configuration
  if (!localCfg) return false;
  // extract extension from the URI
  std::size_t dot = request.uri.rfind('.');
  if (dot == std::string::npos) return false;
  // searches for the extension
  std::string ext = request.uri.substr(dot);
  std::string::size_type pos = ext.find('/');
  if (pos == std::string::npos) pos = ext.find('?');
  if (pos != std::string::npos) ext = ext.erase(pos);
  for (std::size_t i = 0; i < localCfg->cgi_ext.size(); ++i) {
    if (ext == localCfg->cgi_ext[i]) return true;
  }
  return false;
}

// cgi path sanitizer
static std::string cgiPathSanitizer(const std::string& uri, std::string const& root, const LocationConfig* localCfg) {
  std::string local;
  std::string::size_type pos = root.find("./");
  std::string path = (pos != std::string::npos && pos == 0)
    ? root.substr(pos+std::strlen("./")) : root;
  if (path.at(path.size()-1) == '/')
    path.erase(path.size()-1);
  pos = uri.find('.');
  pos = uri.substr(0, pos).rfind('/');
  std::string script = uri.substr(pos+std::strlen("/"));
  pos = script.find('/');
  if (pos != std::string::npos) script.erase(pos);
  if (!localCfg) return path + "/" + script;
    path += localCfg->root;
  if (path.at(path.size()-1) == '/')
    path.erase(path.size()-1);
  return path + "/" + script;
}

bool RequestHandler::applyRedirectIfNeeded(void)
{
  std::string target;

  if (!localCfg)
    return false;
  if (localCfg->redirect.empty())
    return false;

  target = localCfg->redirect;

  if (target[0] != '/')
  {
    response = serverError(500, &srvCfg, request.connect, true,
      "Internal Server Error - Invalid redirect configuration");
    return true;
  }

  if (request.uri == target)
    return false;

  setStatus(301, "Moved Permanently");
  addHeader("Location", target);
  body.clear();
  addHeader("Content-Length", "0");
  addHeader("Connection", request.connect ? "keep-alive" : "close");
  buildResponse();
  return true;
}


// default object ctor
// recieves the server configuration and possibly a pointer to location configuration & envp for CGI execution
RequestHandler::RequestHandler(HttpRequest_t const& req, ServerConfig const& cfg, const LocationConfig* loc, char* const* envp)
  : request(req), srvCfg(cfg), localCfg(loc), cgi(NULL), streamFileSize(0), status_code(0) {
  std::cout << req << std::endl;
  // enforce http request version validation
  if (req.httpVersion != "http/1.0" && req.httpVersion != "http/1.1") {
    response = serverError(505, &srvCfg, false, req.method != HEAD, "HTTP Version Not Supported");
    return;
  }
  std::string effectiveIndex, filePath;
  if (localCfg) {
    filePath = srvCfg.root;
    if (request.uri.find(localCfg->path) != std::string::npos) {
      effectiveIndex = request.uri.substr(localCfg->path.size()); 
      if (effectiveIndex.empty())
        effectiveIndex = localCfg->index.empty() && localCfg->autoindex == 1 ? "" : localCfg->index;
      else if (effectiveIndex[0] == '/')
        effectiveIndex.erase(0, 1);
    }
  }
  else {
    effectiveIndex = request.uri.size() > 1 ? request.uri.substr(1) : (srvCfg.index.empty() ? "" : srvCfg.index);
  }
  std::string effectiveRoot = localCfg ? localCfg->root : srvCfg.root;
  int effectiveAutoIdx = (localCfg && localCfg->autoindex != -1) ? localCfg->autoindex : srvCfg.autoindex;
  std::vector<std::string> const& effectiveMethods = (localCfg && !localCfg->allow_methods.empty()) ? localCfg->allow_methods : srvCfg.allow_methods;
  // allowed methods validation as per previously retrive config
  if (!isMethodAllowed(effectiveMethods, req.method)) {
    response = serverError(405, &srvCfg, req.connect, req.method != HEAD, "Method Not Allowed");
    return ;
  }
  // validates request body size as per config
  long bodySize = BODY_MAX;
  if (localCfg && localCfg->client_max_body_size != -1)
    bodySize = localCfg->client_max_body_size;
  else if (srvCfg.client_max_body_size != -1)
    bodySize = srvCfg.client_max_body_size;
  if (!isBodySize(req.bodySize, bodySize)) {
    response = serverError(413, &srvCfg, req.connect, req.method != HEAD, "Payload Too Large");
    return ;
  }
  if (applyRedirectIfNeeded())
    return;
  try {
    if (isCgiRequest()) {
      cgi = new Cgi(cgiPathSanitizer(request.uri, srvCfg.root, localCfg), envp, request, srvCfg, localCfg);
      if (cgi->getState() == FAILED)
          throw std::runtime_error("CGI could not load PATH environment variables for scripting");
      if (!cgi->set()) {
        delete cgi;
        cgi = NULL;
        throw std::runtime_error("pipe creation failed");
      }
      return ;
    }
    switch (request.method) {
      case GET:
        handleGet(effectiveRoot, effectiveIndex, effectiveAutoIdx);
        break;
      case HEAD:
        handleHead(effectiveRoot, effectiveIndex, effectiveAutoIdx);
        break;
      case POST:
        handlePost(effectiveRoot, effectiveIndex);
        break;
      case DELETE:
        handleDelete(effectiveRoot);
        break;
      default:
        response = serverError(405, &srvCfg, req.connect, true, "Method Not Allowed");
        return ;
    }
  }
  catch (std::exception const& e) {
    response = serverError(500, &srvCfg, req.connect, req.method != HEAD, std::string("Internal Server Error - ") + e.what());
  }
  if (!response.empty())
    return;
  addHeader("Connection", req.connect ? "keep-alive" : "close");
  buildResponse();
}

// copy object ctor
RequestHandler::RequestHandler(RequestHandler const& other)
  : request(other.request), srvCfg(other.srvCfg), localCfg(other.localCfg), cgi(other.cgi),
    headers(other.headers), response(other.response), reason(other.reason),
    body(other.body), streamFilePath(other.streamFilePath), streamFileSize(other.streamFileSize),
    status_code(other.status_code) {}

// private copy assignment 
RequestHandler& RequestHandler::operator=(RequestHandler const& other) {
  static_cast<void>(other);
  return *this;
}

// object destructor
RequestHandler::~RequestHandler() { delete cgi; }

// overload for RequestHandler object debug
std::ostream& operator<<(std::ostream& out, RequestHandler const& put) {
  out << "<<<< HTTP REQUEST HANDLER >>>>\n" << put.getRequest();
  return out << put.getResponse() << "<<<< ---- >>>>"; 
}
