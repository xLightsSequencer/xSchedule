// Whether xSchedule still answers. Used by index.html (core.js, webSocket.js) and by guestbuttons.html, which both have
// a socket and a notification(message, color, priority).

// xSchedule sends its status about once a second. Without news for this long, the connection counts as lost.
var CONNECTION_LOST_MS = 4000;
// a command that arrives later than this is refused by xSchedule: a phone can keep it until its network is back
var COMMAND_COUNTS_MS = 10000;

var lastNews = Date.now(); // when xSchedule was last heard, by web socket or by request
var lastSocketNews = 0; // the same for the web socket alone, which can be dead while it still counts as open
var serverClock; // the time on xSchedule's computer, and when it was that here
var unansweredCommands = []; // sent by web socket
var lostShown = false; // whether the page says that there is no connection
var saidAt = {}; // when a message was last shown

function heardFromServer(response, bySocket) {
  lastNews = Date.now();
  if (bySocket) {
    lastSocketNews = lastNews;
    var answered = unansweredCommands.indexOf(response.command);
    if (answered >= 0) unansweredCommands.splice(answered, 1);
  }
  if (response.time != undefined) {
    // read as UTC, so that no daylight saving time gets in the way
    var time = Date.parse(String(response.time).replace(' ', 'T') + 'Z');
    if (!isNaN(time)) serverClock = { time: time, at: lastNews };
  }
}

function connectionLost() {
  return Date.now() - lastNews > CONNECTION_LOST_MS;
}

function socketAlive() {
  return socket.readyState == 1 && Date.now() - lastSocketNews <= CONNECTION_LOST_MS;
}

// Until when a command sent now counts, on xSchedule's clock. Undefined before the first status.
function commandNotAfter() {
  if (serverClock == undefined) return undefined;
  return new Date(serverClock.time + Date.now() - serverClock.at + COMMAND_COUNTS_MS).toISOString().slice(0, 19).replace('T', ' ');
}

function sendSocketCommand(name, param, reference, pass) {
  var message = { "Type": "Command", "Command": name };
  if (pass != undefined) message.Pass = pass;
  if (param != undefined) message.Parameters = String(param);
  if (reference != undefined) message.Reference = reference;
  var notAfter = commandNotAfter();
  if (notAfter != undefined) message.NotAfter = notAfter;
  socket.send(JSON.stringify(message));
  unansweredCommands.push(name);
}

// Not again while the same message is still on the page: a slider sends 5 commands a second.
function sayOnce(text) {
  if (Date.now() - (saidAt[text] || 0) < 5000) return;
  saidAt[text] = Date.now();
  notification(text, 'danger', '0');
}

function sayNotSent(name) {
  sayOnce('No connection to xSchedule: "' + name + '" was not sent.');
}

function sayNoAnswer(name) {
  sayOnce('No answer from xSchedule: "' + name + '" may not have arrived.');
}

// Leaves an equal text alone: a screen reader may read an alert again each time it is written.
function setAlertText(selector, text) {
  $(selector).filter(function() {
    return this.textContent != text;
  }).text(text);
}

function checkConnection() {
  var lost = lostShown = connectionLost();
  $('#connectionLost').toggle(lost);
  if (lost) {
    setAlertText('#connectionLost', 'No connection to xSchedule. Trying again... This page shows how it was at ' + new Date(lastNews).toLocaleTimeString() + '.');
    unansweredCommands.forEach(sayNoAnswer);
    unansweredCommands = [];
  }
  // it doesn't notice by itself that the network is gone, and a new one is needed anyway
  if (socket.readyState == 1 && !socketAlive()) socket.refresh();
}

$(document).ready(function() {
  $('#connectionLost').hide();
  socket.addEventListener('open', function() {
    lastSocketNews = Date.now();
  });
  window.setInterval(checkConnection, 1000);
});
