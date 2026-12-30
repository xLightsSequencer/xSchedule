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
#include "sha1.h"

#include <wx/buffer.h>
#include <wx/base64.h>
#include <wx/filename.h>

#include <algorithm>
#include <cctype>
#include <cstring>

// Nothing the web UI sends comes close; anything bigger is refused rather than buffered.
#define MAX_REQUEST_SIZE (1024 * 1024)
#define MAX_MESSAGE_SIZE (1024 * 1024)
// more than this waiting to go means the client isn't reading
#define MAX_OUTBOUND (32 * 1024 * 1024)
// a client that has not taken what we sent for this long is dropped
#define OUTBOUND_TIMEOUT std::chrono::seconds(20)
// browsers keep idle connections open; they open a new one when they need it
#define IDLE_TIMEOUT std::chrono::minutes(2)
// a request (or websocket frame) still arriving after this is from a client trickling bytes to hold the connection
#define REQUEST_TIMEOUT std::chrono::seconds(30)
// requests handled per socket event; the rest wait for the next pass of the event loop so the show keeps running
#define MAX_REQUESTS_PER_EVENT 16

static bool StartsWithNoCase(const std::string &s, size_t pos, const char *prefix)
{
    size_t len = strlen(prefix);
    if (s.size() - pos < len)
        return false;
    for (size_t i = 0; i < len; ++i) {
        if (std::tolower((unsigned char)s[pos + i]) != prefix[i])
            return false;
    }
    return true;
}

HttpRequestScan HttpScanRequest(const std::string &data, size_t &scanFrom, size_t maxSize)
{
    HttpRequestScan res;

    // find the blank line that ends the headers, resuming where the last look stopped
    size_t start = scanFrom > 3 ? scanFrom - 3 : 0;
    size_t crlf = data.find("\n\r\n", start);
    size_t lf = data.find("\n\n", start);
    size_t headerEnd;
    size_t bodyStart;
    if (crlf != std::string::npos && (lf == std::string::npos || crlf < lf)) {
        headerEnd = crlf + 1;
        bodyStart = crlf + 3;
    } else if (lf != std::string::npos) {
        headerEnd = lf + 1;
        bodyStart = lf + 2;
    } else {
        scanFrom = data.size();
        res.result = data.size() > maxSize ? HttpRequestScan::TooLarge : HttpRequestScan::Incomplete;
        return res;
    }

    bool hasLength = false;
    unsigned long long contentLength = 0;
    size_t lineStart = 0;
    while (lineStart < headerEnd) {
        size_t lineEnd = data.find('\n', lineStart);
        if (lineEnd == std::string::npos || lineEnd > headerEnd)
            lineEnd = headerEnd;
        if (StartsWithNoCase(data, lineStart, "content-length:")) {
            size_t p = lineStart + 15;
            while (p < lineEnd && (data[p] == ' ' || data[p] == '\t'))
                ++p;
            size_t digits = p;
            unsigned long long value = 0;
            while (p < lineEnd && std::isdigit((unsigned char)data[p])) {
                value = value * 10 + (data[p] - '0');
                if (value > maxSize) {
                    res.result = HttpRequestScan::TooLarge;
                    return res;
                }
                ++p;
            }
            bool anyDigits = p != digits;
            while (p < lineEnd && (data[p] == ' ' || data[p] == '\t' || data[p] == '\r'))
                ++p;
            if (!anyDigits || p != lineEnd || (hasLength && value != contentLength)) {
                res.result = HttpRequestScan::BadRequest;
                return res;
            }
            hasLength = true;
            contentLength = value;
        }
        lineStart = lineEnd + 1;
    }

    size_t total;
    if (hasLength) {
        total = bodyStart + (size_t)contentLength;
    } else if (StartsWithNoCase(data, 0, "get ") || StartsWithNoCase(data, 0, "head ")) {
        total = bodyStart;
    } else {
        // a body without a Content-Length is taken as everything received, as before
        total = std::max(bodyStart, data.size());
    }

    if (total > maxSize) {
        res.result = HttpRequestScan::TooLarge;
        return res;
    }
    res.length = total;
    res.result = data.size() < total ? HttpRequestScan::Incomplete : HttpRequestScan::Complete;
    return res;
}

HttpConnection::HttpConnection(HttpServer *server, wxSocketBase *socket) :
	_server(server),
	_socket(socket),
	_isWebSocket(false),
	_message(NULL)
{
	_lastActivity = std::chrono::steady_clock::now();
	if (!_socket->GetPeer(_address))
		wxLogMessage(_("accepted a new connection from <unknown> (socket %d)"), (int)socket->GetSocket());
	else
		wxLogMessage(_("accepted a new connection from %s:%u (socket %d)"), _address.IPAddress(), _address.Service(), (int)socket->GetSocket());
}

HttpConnection::~HttpConnection()
{
    if (_socket != nullptr)
        wxLogMessage(_("connection closed (socket %d)"), (int)_socket->GetSocket());
    delete _message;
}

bool HttpConnection::Queue(const void *data, size_t length)
{
    if (_failed || _socket == nullptr)
        return false;
    if (_outbound.size() - _outboundSent + length > MAX_OUTBOUND) {
        _failed = true;
        return false;
    }
    if (_outboundSent > 0 && _outboundSent >= _outbound.size() / 2) {
        // drop what has already gone rather than let the buffer grow
        _outbound.erase(0, _outboundSent);
        _outboundSent = 0;
    }
    _outbound.append((const char *)data, length);
    FlushOutbound();
    return !_failed;
}

void HttpConnection::FlushOutbound()
{
    if (_socket == nullptr)
        return;

    // Never wait here: this runs on the main thread, and a blocking write to a client that stopped reading
    // (a phone that left the wifi) used to hold up the show until it timed out.
    _socket->SetFlags(wxSOCKET_NOWAIT);
    while (HasOutbound()) {
        size_t left = _outbound.size() - _outboundSent;
        _socket->Write(_outbound.data() + _outboundSent, (wxUint32)std::min(left, (size_t)(64 * 1024)));
        size_t written = _socket->LastWriteCount();
        _outboundSent += written;
        if (_socket->Error() && _socket->LastError() != wxSOCKET_WOULDBLOCK) {
            _failed = true;
            break;
        }
        if (written == 0)
            break;
    }

    if (!HasOutbound()) {
        _outbound.clear();
        _outboundSent = 0;
        _outboundWaiting = false;
    } else if (!_outboundWaiting) {
        _outboundWaiting = true;
        _outboundSince = std::chrono::steady_clock::now();
    }
    UpdateNotify();
}

void HttpConnection::UpdateNotify()
{
    if (_socket != nullptr)
        _socket->SetNotify(wxSOCKET_INPUT_FLAG | wxSOCKET_LOST_FLAG | (HasOutbound() ? wxSOCKET_OUTPUT_FLAG : 0));
}

bool HttpConnection::IsStale(std::chrono::steady_clock::time_point now) const
{
    if (_failed || _socket == nullptr)
        return true;
    if (_closing && !HasOutbound())
        return true;
    if (HasOutbound() && now - _outboundSince > OUTBOUND_TIMEOUT)
        return true;
    if (_partial && now - _partialSince > REQUEST_TIMEOUT)
        return true;
    return !_isWebSocket && !HasOutbound() && IsIdle(now);
}

bool HttpConnection::IsIdle(std::chrono::steady_clock::time_point now) const
{
    return now - _lastActivity > IDLE_TIMEOUT;
}

void HttpConnection::Refuse(HttpStatus::HttpStatusCode code)
{
    HttpRequest request(*this);
    HttpResponse response(*this, request, code);
    response.AddHeader("Connection", "close");
    SendResponse(response);
    _pending.clear();
    _closing = true;
}

bool HttpConnection::HandleRequest()
{
    _lastActivity = std::chrono::steady_clock::now();
    _socket->SetFlags(wxSOCKET_NOWAIT);

    // read what has arrived; a request (or websocket frame) can be split over several reads
    std::string &input = _isWebSocket ? _frames : _pending;
    char buffer[16 * 1024];
    // while requests are queued from earlier, more is only read up to the cap
    while (input.size() <= 2 * MAX_REQUEST_SIZE) {
        _socket->Read(buffer, sizeof(buffer));
        if (_socket->LastReadCount() == 0)
            break;
        input.append(buffer, _socket->LastReadCount());
    }

    if (_closing || _failed)
    {
        // a refused request or a closed websocket: nothing more is read from this client
        _pending.clear();
        _frames.clear();
        return false;
    }

    if (_isWebSocket) {
        bool res = ParseFrames();
        _partial = _partial && !_frames.empty();
        if (!_frames.empty() && !_partial) {
            _partial = true;
            _partialSince = _lastActivity;
        }
        return res;
    }

    return HandlePending();
}

bool HttpConnection::HandleQueuedRequests()
{
    if (_closing || _failed || _socket == nullptr)
    {
        _queuedRequests = false;
        return false;
    }
    return HandlePending();
}

bool HttpConnection::HandlePending()
{
    bool result = false;
    int handled = 0;
    _queuedRequests = false;
    while (!_pending.empty() && !_isWebSocket && !_closing && !_failed) {
        if (_expected != 0 && _pending.size() < _expected)
            break; // still waiting for the body
        if (handled >= MAX_REQUESTS_PER_EVENT) {
            _queuedRequests = true;
            break;
        }

        HttpRequestScan scan = HttpScanRequest(_pending, _headerScan, MAX_REQUEST_SIZE);
        if (scan.result == HttpRequestScan::Incomplete) {
            _expected = scan.length;
            break;
        }
        if (scan.result == HttpRequestScan::TooLarge) {
            wxLogMessage(_("request over %d bytes refused"), (int)MAX_REQUEST_SIZE);
            Refuse(HttpStatus::RequestEntityTooLarge);
            return false;
        }
        if (scan.result == HttpRequestScan::BadRequest) {
            Refuse(HttpStatus::BadRequest);
            return false;
        }

        wxString content(_pending.data(), scan.length);
        _pending.erase(0, scan.length);
        _headerScan = 0;
        _expected = 0;

        result = HandleHttpRequest(content);
        ++handled;
    }

    if (_isWebSocket && !_pending.empty()) {
        // frames sent straight after the handshake
        _frames.append(_pending);
        _pending.clear();
        result = ParseFrames();
    }

    // a request that is only partly here starts the clock on how long it may take to arrive
    bool waiting = !_queuedRequests && !_closing && !_failed && (!_pending.empty() || !_frames.empty());
    if (waiting && !_partial) {
        _partial = true;
        _partialSince = std::chrono::steady_clock::now();
    } else if (!waiting) {
        _partial = false;
    }

    return result;
}

bool HttpConnection::HandleHttpRequest(const wxString &content)
{
	HttpRequest request(*this, content);
	_closeAfterAnswer = request.WantsClose();
	const bool result = AnswerHttpRequest(request);
	if (_closeAfterAnswer && !_isWebSocket)
	{
		// anything after this request is not answered
		_pending.clear();
		_closing = true;
	}
	return result;
}

bool HttpConnection::AnswerHttpRequest(HttpRequest &request)
{
	if (request.Method() == "GET")
	{
		if (request["Upgrade"].CmpNoCase("websocket") == 0)
		{
			if (!request["Host"].IsEmpty() && !request["Connection"].IsEmpty() &&
				!request["Sec-WebSocket-Key"].IsEmpty() && !request["Sec-WebSocket-Version"].IsEmpty())
				return WebSocketHandshake(request);
			else
			{
				HttpResponse hr(*this, request, HttpStatus::BadRequest);
				return SendResponse(hr);
			}
		}
		else
		{
			if (_server->_context.RequestHandler)
			{
				if (_server->_context.RequestHandler(*this, request))
					return true;
			}

			// Nothing is served unless the request handler claims it. This used to fall back to serving any file
			// below the current directory, without authentication and even in API-only mode.
			HttpResponse response(*this, request, HttpStatus::NotFound);

			return SendResponse(response);
		}
	}
	else
	{
		// all others requests are routed to custom implementations
		if (_server->_context.RequestHandler)
		{
			if (_server->_context.RequestHandler(*this, request))
				return true;
		}
		// without an answer the client waits, holding the connection open
		HttpResponse hr(*this, request, HttpStatus::MethodNotAllowed);
		return SendResponse(hr);
	}
}

bool HttpConnection::SendResponse(HttpResponse &response)
{
    std::string out;
    wxString row = wxString::Format("%s %d %s\r\n", response.Version(), response.Status().Code(), response.Status().Description());
    out.append(row.ToAscii(), row.Length());
    for (size_t i = 0; i < response.Headers().Count(); i++) {
        wxString header = response[i];
        out.append(header.ToAscii(), header.Length());
    }
    // Without a length the client can only find the end of the body when the connection closes, which we only do when asked.
    // 1xx, 204 and 304 responses must not have one.
    int code = response.Status().Code();
    if (response["Content-Length"].IsEmpty() && code >= 200 && code != HttpStatus::NoContent && code != HttpStatus::NotModified) {
        out += wxString::Format("Content-Length: %zu\r\n", response._content.GetDataLen()).ToStdString();
    }
    if (code != HttpStatus::SwitchingProtocols && response["Connection"].IsEmpty()) {
        if (_closeAfterAnswer)
            out += "Connection: close\r\n";
        else if (response._request.Version().CmpNoCase("HTTP/1.0") == 0)
            out += "Connection: keep-alive\r\n";
    }
    out.append("\r\n");
    if (!response._content.IsEmpty())
        out.append((const char *)response._content.GetData(), response._content.GetDataLen());

    return Queue(out.data(), out.size());
}

bool HttpConnection::SendMessage(WebSocketMessage &message)
{
    std::string frame;

    frame += (char)(0x80 | message._type); // final + type

    wxUint64 length = message._content.GetDataLen();
    if (length > 0xFFFF) {
        frame += (char)127;
        // network byte order
        for (int i = 7; i >= 0; i--)
            frame += (char)((length >> (i * 8)) & 0xFF);
    } else if (length > 125) {
        frame += (char)126;
        frame += (char)((length >> 8) & 0xFF);
        frame += (char)(length & 0xFF);
    } else {
        frame += (char)length;
    }

    frame.append((const char *)message._content.GetData(), message._content.GetDataLen());
    return Queue(frame.data(), frame.size());
}

bool HttpConnection::Close()
{
	wxASSERT(_socket);

	bool result = _socket->Close();
	_socket = NULL;

	return result;
}

bool HttpConnection::ParseFrames()
{
    // only whole frames are handled; the rest waits for the next read
    size_t pos = 0;
    while (!_failed && !_closing) {
        const wxUint8 *data = (const wxUint8 *)_frames.data() + pos;
        size_t available = _frames.size() - pos;
        if (available < 2)
            break;

        bool final = (data[0] & 0x80) != 0;
        if ((data[0] & 0x70) != 0) {
            wxLogWarning("reserved bits must be 0");
            _failed = true;
            break;
        }
        WebSocketMessage::Opcode type = (WebSocketMessage::Opcode)(data[0] & 0x0F);
        bool control = (type & 0x08) != 0;

        size_t start = 2;
        wxUint64 length = data[1] & 0x7F;
        if (length == 126) {
            if (available < 4)
                break;
            length = ((wxUint64)data[2] << 8) | data[3];
            start = 4;
        } else if (length == 127) {
            if (available < 10)
                break;
            length = 0;
            for (int i = 0; i < 8; i++)
                length = (length << 8) | data[2 + i];
            start = 10;
        }
        size_t already = (_message != nullptr && !control) ? _message->_content.GetDataLen() : 0;
        if (length > MAX_MESSAGE_SIZE || already + length > MAX_MESSAGE_SIZE || (control && (length > 125 || !final))) {
            wxLogWarning("websocket frame too large or invalid");
            _failed = true;
            break;
        }

        // clients must mask every frame (RFC 6455 5.1)
        if ((data[1] & 0x80) == 0) {
            wxLogWarning("websocket frame from the client is not masked");
            _failed = true;
            break;
        }
        wxUint8 mask[4] = { 0 };
        if (available < start + 4)
            break;
        memcpy(mask, data + start, 4);
        start += 4;
        if (available < start + length)
            break;

        WebSocketMessage *message;
        WebSocketMessage controlMessage(type);
        if (control) {
            // control frames can arrive between the pieces of a fragmented message
            message = &controlMessage;
        } else {
            if (_message == nullptr) {
                if (type == WebSocketMessage::Continuation) {
                    wxLogWarning("websocket continuation without a message");
                    _failed = true;
                    break;
                }
                _message = new WebSocketMessage(type);
            } else if (type != WebSocketMessage::Continuation) {
                // a new message cannot start before the fragmented one ends (RFC 6455 5.4)
                wxLogWarning("websocket message started inside a fragmented message");
                _failed = true;
                break;
            }
            message = _message;
        }
        wxUint8 *payload = (wxUint8 *)message->_content.GetAppendBuf(length);
        for (size_t i = 0; i < length; i++)
            payload[i] = data[start + i] ^ mask[i % 4];
        message->_content.UngetAppendBuf(length);
        pos += start + (size_t)length;

        if (final) {
            if (_server->_context.MessageHandler)
                _server->_context.MessageHandler(*this, *message);

            if (message->_type == WebSocketMessage::Ping) {
                WebSocketMessage wsm(WebSocketMessage::Pong);
                wsm._content = message->_content;
                SendMessage(wsm);
            } else if (message->_type == WebSocketMessage::Close) {
                WebSocketMessage wsm(WebSocketMessage::Close);
                SendMessage(wsm);
                _closing = true;
            }

            if (!control) {
                delete _message;
                _message = nullptr;
            }
        }
    }

    if (_failed || _closing)
        _frames.clear();
    else if (pos > 0)
        _frames.erase(0, pos);

    return !_failed;
}

bool HttpConnection::WebSocketHandshake(HttpRequest &request)
{
	static const char *magic = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

	// a page from another site must not get a websocket that runs with this machine's login
	if (HttpIsCrossSiteRequest(request))
	{
		wxLogWarning("cross-site websocket refused");
		HttpResponse hr(*this, request, HttpStatus::Forbidden);
		return SendResponse(hr);
	}

	if (request["Sec-WebSocket-Version"] != "13")
    {
        HttpResponse hr(*this, request, HttpStatus::UpgradeRequired);
		return SendResponse(hr);
    }

	wxString handshake = wxString::Format("%s%s", request["Sec-WebSocket-Key"], magic);

	SHA1Context ctx = { 0 };
	uint8_t     sha[20] = { 0 };

	SHA1Reset(&ctx);
	SHA1Input(&ctx, (unsigned char *)(const char *)handshake.c_str(), handshake.Length());
	SHA1Result(&ctx, sha);

	HttpResponse response(*this, request, HttpStatus::SwitchingProtocols);
	response.AddHeader("Upgrade", "websocket");
	response.AddHeader("Connection", "Upgrade");
	if (!request["Sec-WebSocket-Protocol"].IsEmpty())
		response.AddHeader("Sec-WebSocket-Protocol", request["Sec-WebSocket-Protocol"]);
	response.AddHeader("Sec-WebSocket-Accept", wxBase64Encode(sha, 20));

	SendResponse(response);

	_isWebSocket = true;

	return true;
}
