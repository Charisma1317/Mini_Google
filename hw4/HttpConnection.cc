/*
 * Copyright ©2025 Chris Thachuk & Naomi Alterman.  All rights reserved.
 * Permission is hereby granted to students registered for University of
 * Washington CSE 333 for use solely during Autumn Quarter 2025 for
 * purposes of the course.  No other use, copying, distribution, or
 * modification is permitted without prior written consent. Copyrights
 * for third-party components of this work must be honored.  Instructors
 * interested in reusing these course materials should contact the
 * author.
 */

#include <stdint.h>
#include <boost/algorithm/string.hpp>
#include <boost/lexical_cast.hpp>
#include <map>
#include <string>
#include <vector>

#include "./HttpRequest.h"
#include "./HttpUtils.h"
#include "./HttpConnection.h"

using std::map;
using std::string;
using std::vector;

namespace hw4 {

static const char *kHeaderEnd = "\r\n\r\n";
static const int kHeaderEndLen = 4;

bool HttpConnection::GetNextRequest(HttpRequest *const request) {
  // Use WrappedRead from HttpUtils.cc to read bytes from the files into
  // private buffer_ variable. Keep reading until:
  // 1. The connection drops
  // 2. You see a "\r\n\r\n" indicating the end of the request header.
  //
  // Hint: Try and read in a large amount of bytes each time you call
  // WrappedRead.
  //
  // After reading complete request header, use ParseRequest() to parse into
  // an HttpRequest and save to the output parameter request.
  //
  // Important note: Clients may send back-to-back requests on the same socket.
  // This means WrappedRead may also end up reading more than one request.
  // Make sure to save anything you read after "\r\n\r\n" in buffer_ for the
  // next time the caller invokes GetNextRequest()!

  // STEP 1:
  const int read_size = 16384;
  unsigned char buf[read_size];

  while (true) {
    size_t header_end = buffer_.find(kHeaderEnd);
    if (header_end != string::npos) {
      string complete_request = buffer_.substr(0, header_end + kHeaderEndLen);
      buffer_ = buffer_.substr(header_end + kHeaderEndLen);
      *request = ParseRequest(complete_request);
      return true;
    }

    int num_read = WrappedRead(fd_, buf, read_size);
    if (num_read <= 0) {
      return false;
    }
    buffer_.append(reinterpret_cast<char *>(buf), num_read);
  }
}

bool HttpConnection::WriteResponse(const HttpResponse &response) const {
  // We use a reinterpret_cast<> to cast between unrelated pointer types, and
  // a static_cast<> to perform a conversion from an unsigned type to its
  // corresponding signed one.
  string str = response.GenerateResponseString();
  int res = WrappedWrite(fd_,
                         reinterpret_cast<const unsigned char*>(str.c_str()),
                         str.length());

  if (res != static_cast<int>(str.length()))
    return false;
  return true;
}

HttpRequest HttpConnection::ParseRequest(const string &request) const {
  HttpRequest req("/");  // by default, get "/".

  // Plan for STEP 2:
  // 1. Split the request into different lines (split on "\r\n").
  // 2. Extract the URI from the first line and store it in req.URI.
  // 3. For the rest of the lines in the request, track the header name and
  //    value and store them in req.headers_ (e.g. HttpRequest::AddHeader).
  //
  // Hint: Take a look at HttpRequest.h for details about the HTTP header
  // format that you need to parse.
  //
  // You'll probably want to look up boost functions for:
  // - Splitting a string into lines on a "\r\n" delimiter
  // - Trimming whitespace from the end of a string
  // - Converting a string to lowercase.
  //
  // Note: If a header is malformed, skip that line.

  // STEP 2:
  vector<string> lines;
  boost::split(lines, request, boost::is_any_of("\r\n"));

  if (lines.size() > 0) {
    vector<string> tokens;
    boost::split(tokens, lines[0], boost::is_any_of(" "));
    if (tokens.size() >= 2) {
      req.set_uri(tokens[1]);
    }
  }

  for (size_t i = 1; i < lines.size(); i++) {
    string line = lines[i];
    boost::trim(line);
    if (line.empty())
      continue;
    size_t colon_pos = line.find(':');
    if (colon_pos == string::npos) {
      continue;
    }
    string header_name = line.substr(0, colon_pos);
    string header_value = line.substr(colon_pos + 1);
    boost::trim(header_name);
    boost::trim(header_value);
    req.AddHeader(header_name, header_value);
  }

  return req;
}

}  // namespace hw4
