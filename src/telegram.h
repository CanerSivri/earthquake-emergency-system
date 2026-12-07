// telegram.h - Telegram Bot API over HTTPS.
//
// - sendMessage: POST https://api.telegram.org/bot<token>/sendMessage
// - getUpdates : asks Telegram for new chat messages, used for /status
// The server certificate is verified with the root CA in certs.h (no
// setInsecure()). The URL contains the bot token, so it is never printed.
// Commands are only accepted from the chat ID in secrets.h; messages from
// anybody else are ignored.
//
// Only used by the network task: an HTTPS request blocks for ~1-3 s.

#pragma once

namespace telegram {

// Send a text message to our chat. Returns true on success (HTTP 200).
bool send(const char* text);

// Check for new commands and answer /status. Returns false on a network error.
bool poll();

}  // namespace telegram
