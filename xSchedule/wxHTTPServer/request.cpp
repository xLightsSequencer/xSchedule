// Copyright (c) 2014 framerik <framerik@gmail.com>
// All rights reserved
//
// This library is dual-licensed: you can redistribute it and/or modify it under the terms
// of the GNU General Public License version 2 as published by the Free Software Foundation.
// For the terms of this license, see <http://www.gnu.org/licenses/>.
//
// You are free to use this library under the terms of the GNU General Public License, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// See the GNU General Public License for more details.
//
// If you find this project useful and wish to donate you can do with an
// Amazon Gift Cards - E-mail Delivery https://www.amazon.it/gp/product/B005VG4G3U/gcrnsts

#include "wxhttpserver.h"
#include "pathutil.h"

HttpRequest::HttpRequest(HttpConnection &connection) :
	_connection(connection)
{
}

HttpRequest::HttpRequest(HttpConnection &connection, const wxString &input) :
	_connection(connection)
{
	Parse(input);
}

void HttpRequest::Parse(const wxString &input)
{
	// the rows end at the empty one, what follows is the data. No escape character: a backslash is only a backslash
	size_t headersEnd = input.length();
	size_t dataStart = input.length();
	for (size_t from = 0, lf; (lf = input.find('\n', from)) != wxString::npos; from = lf + 1)
	{
		if (lf == from || (lf == from + 1 && input[from] == '\r'))
		{
			headersEnd = from;
			dataStart = lf + 1;
			break;
		}
	}
	wxArrayString rows = wxSplit(input.Left(headersEnd), '\n', '\0');
    _data = input.Mid(dataStart);

	if (rows.Count() > 0)
	{
		wxArrayString tokens = wxSplit(rows[0], ' ', '\0');

		if (tokens.Count() > 0)
			_method = tokens[0].Trim(true).Trim(false);
		if (tokens.Count() > 1)
			_uri = tokens[1].Trim(true).Trim(false);
		if (tokens.Count() > 2)
			_version = tokens[2].Trim(true).Trim(false);

		wxLogMessage("new request: Method '%s', URI '%s', Version '%s'", _method, _uri, _version);

		for (size_t i = 1; i < rows.Count(); i++)
		{
			int index = rows[i].Find(':');

			if (index != -1)
			{
				wxString key = rows[i].Mid(0, index);
				key.Trim(true).Trim(false);

				wxString value = rows[i].Mid(index + 1);
				value.Trim(true).Trim(false);

				_headers.Add(key, value);
			}
		}
	}
}

bool HttpRequest::WantsClose() const
{
	bool keep = _version.CmpNoCase("HTTP/1.0") != 0;
	for (auto option : wxSplit(_headers["Connection"], ',', '\0'))
	{
		option.Trim(true).Trim(false);
		if (option.CmpNoCase("close") == 0)
			return true;
		if (option.CmpNoCase("keep-alive") == 0)
			keep = true;
	}
	return !keep;
}

bool HttpIsCrossSiteRequest(const HttpRequest &request)
{
	return HttpIsCrossSite(request.Host().utf8_string(), request["Origin"].utf8_string(), request["Referer"].utf8_string(),
		request["Sec-Fetch-Site"].utf8_string());
}
