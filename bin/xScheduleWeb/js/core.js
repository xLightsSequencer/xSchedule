$(document).ready(function() {
  // fall back to polling whenever the web socket gives no news (it may drop and reconnect at any time)
  window.setInterval(function() {
    if (!socketAlive()) {
      updateStatus();
    }
  }, 1000);
  // a phone that wakes up asks at once, instead of a second later
  document.addEventListener('visibilitychange', function() {
    if (!document.hidden) updateStatus();
  });

  loadUISettings();
  navLoadPlaylists();
  navLoadPlugins();
  checkLogInStatus();
  loadXyzzyData();
  loadXyzzy2Data();


  // //Add Hover effect to menus
  // jQuery('ul.nav li.dropdown').hover(function() {
  //   jQuery(this).find('.dropdown-menu').stop(true, true).delay(200).fadeIn();
  // }, function() {
  //   jQuery(this).find('.dropdown-menu').stop(true, true).delay(200).fadeOut();
  // });


  // if mobile
  if (/Android|webOS|iPhone|iPad|iPod|BlackBerry/i.test(navigator.userAgent)) {
    $('#toggleButtonContainer').attr('class',
      'col-md-5 text-center nav-buttons');
    $('#nutcrackerLogo').attr('height',
      '30px');
  }

});
//global status
var playingStatus = `{status: "unknown"}`;

// answered and failed are optional
function updateStatus(answered, failed) {
  $.ajax({
    url: '/xScheduleQuery?Query=GetPlayingStatus',
    dataType: "json",
    timeout: CONNECTION_LOST_MS,
    success: function(response) {
      heardFromServer(response, false);
      playingStatus = response;
      updateNavStatus();
      if (response.status != undefined) {
        callRegisteredForStatus(response);
      }
      if (answered) answered();
    },
    error: failed
  });
}

var registeredForStatus = [];
var availableMatrices;
var xyzzyHighScore;
var xyzzy2HighScore;
var uiSettings;

function loadUISettings(resetToDefault) {
  $.ajax({
    type: "GET",
    url: '/xScheduleStash?Command=Retrieve&Key=uiSettings',
    success: function(response) {

      if (response.result == "not logged in") {
        window.location.href = "login.html";
      } else {
        var stored;
        try {
          stored = (typeof response === "string") ? JSON.parse(response) : response;
        } catch (e) {
          // can't be read: the same as nothing stored
        }
        if (stored == undefined || response.result == 'failed' && response.message == '' || resetToDefault == true) {
          var defaultSettings = {
            "webName": "xLights Scheduler",
            "webColor": "#004800",
            "notificationLevel": "1",
            "pages": [{
              "page": "home",
              "values": [true, false]
            }, {
              "page": "playlists",
              "values": [true, true]
            }, {
              "page": "settings",
              "values": [true, true]
            }],
            "navbuttons": [{
              "random": true,
              "steplooping": false,
              "playlistlooping": true,
              "volumeMute": true,
              "brightnessLevel": false,
              "outputtolights": true,
              "toggleMute": false
            }]
          };

          if (resetToDefault == true) {
            // only what was saved is shown: a failed reset leaves everything as it was
            storeKey('uiSettings', JSON.stringify(defaultSettings), '10', function() {
              notification("Loaded Default Settings", "info", "0");
              uiSettings = defaultSettings;
              if (currentPage == 'settings')
                loadSettings();
              populateUI();
            });
            window.scrollTo(0, 0);
            return;
          }
          // nothing is stored yet: the page works with the defaults, also when they can't be saved
          storeKey('uiSettings', JSON.stringify(defaultSettings), '10');
          notification("Loaded Default Settings", "info", "0");
          uiSettings = defaultSettings;
          if (getQueryVariable("plugin") == false)
            populateSideBar();

          if (currentPage == 'settings')
            loadSettings();
          window.scrollTo(0, 0);
        } else {
          if (getQueryVariable("plugin") == false) {
            populateSideBar();
          }
          uiSettings = stored;
        }
        populateUI();
      }


    },
    error: function(response) {},
  });
}

function getPage(settings, pageName) {
  for (var page in settings.pages) {
    if (settings.pages[page].page == pageName) {
      return settings.pages[page];
    }
  }
}

// function getToggleButton(settings, buttonName) {
//   for (var page in settings.navbuttons) {
//     if (settings.navbuttons[page].page == pageName) {
//       return settings.navbuttons[page];
//     }
//   }
// }


function populateUI() {
  $('#headerName').text(uiSettings.webName);
  $('#nav, #tabBar').css("background-color", uiSettings.webColor);
  $('#nav, #tabBar').toggleClass('nav-light', isLightColor($('#nav').css("background-color")));
  document.title = uiSettings.webName;
  $('#toggleButtonContainer').html("");
  //Nav Buttons
  if (uiSettings.navbuttons[0].random == true)
    $('#toggleButtonContainer').append(`<button onclick="runCommand('Toggle current playlist random')" id="random" title="Randomize Playlist" class="btn btn-default glyphicon glyphicon-random" disabled></button>`);
  if (uiSettings.navbuttons[0].steplooping == true)
    $('#toggleButtonContainer').append(`<button onclick="runCommand('Toggle loop current step')" id="steplooping" title="Loop Current Step" class="btn btn-default glyphicon glyphicon-repeat" disabled></button>`);
  if (uiSettings.navbuttons[0].playlistlooping == true)
    $('#toggleButtonContainer').append(`<button onclick="runCommand('Toggle current playlist loop')" id="playlistlooping" title="Loop Playlist" class="btn btn-default glyphicon glyphicon-refresh " disabled></button>`);
  // the volume and brightness buttons open a slider
  if (uiSettings.navbuttons[0].volumeMute == true) {
    $('#toggleButtonContainer').append(levelControl('volumeMute', 'Volume', 'glyphicon-volume-off', 'volume',
      `<button type="button" class="btn btn-default btn-block" onclick="runCommand('Toggle mute')">Mute / unmute</button>`));
    wireLevelSlider('volume', 'Set volume to');
  }
  if (uiSettings.navbuttons[0].brightnessLevel == true) {
    $('#toggleButtonContainer').append(levelControl('brightnessLevel', 'Brightness', 'glyphicon-flash', 'brightness', ''));
    wireLevelSlider('brightness', 'Set brightness to n%');
  }
  if (uiSettings.navbuttons[0].outputtolights == true)
    $('#toggleButtonContainer').append(`<button onclick="runCommand('Toggle output to lights')" class="btn btn-danger glyphicon glyphicon-eye-open" id="outputtolights" title="Toggle Output to lights" type="button"></button>`);
  if (uiSettings.navbuttons[0].toggleMute == true)
    $('#toggleButtonContainer').append(`<button onclick="runCommand('Toggle mute')" class="btn btn-danger glyphicon glyphicon-eye-open" id="toggleMute"  title="Toggle Mute " type="button"></button>`);

  //help button
  $('#toggleButtonContainer').append(`<button id="helpButton" class="btn btn-info glyphicon glyphicon-info-sign" type="button" title="Click for assistance" data-toggle="modal" data-target="#help"></button>`);
  updateHelpButton();
  //Populate Button State
  updateNavStatus();
  populateSideBar();
}


// Not every page has a help window
function updateHelpButton() {
  $('#helpButton').toggle($('#help').length > 0);
}

// Whether white text would be hard to read (less than 3:1) on this colour, given as the browser's "rgb(r, g, b)"
function isLightColor(rgb) {
  var parts = String(rgb).match(/[\d.]+/g);
  if (parts == null || parts.length < 3) return false;
  var light = parts.slice(0, 3).map(function(part) {
    var c = part / 255;
    return c <= 0.03928 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4);
  });
  return 0.2126 * light[0] + 0.7152 * light[1] + 0.0722 * light[2] > 0.3;
}

function checkLogInStatus() {
  if (playingStatus.status == 'unknown') {
    $.ajax({
      url: '/xScheduleQuery?Query=GetPlayingStatus',
      dataType: "json",
      success: function(response) {
        if (response.result == "not logged in") {
          window.location.href = "login.html";
        }
      }

    });
  } else if (playingStatus.result == "not logged in") {
    window.location.href = "login.html";
  }


}


function navLoadPlaylists() {
  $.ajax({
    url: '/xScheduleQuery?Query=GetPlayLists',
    dataType: "json",
    success: function(response) {
      response.playlists.forEach(function(playlist) {
        var link = $('<a>').attr('href', pageUrl('page', 'playlists', playlist.name)).text(playlist.name).on('click', function(event) {
          if (!followPageLink(event, 'page', 'playlists', playlist.name)) event.preventDefault();
        });
        $("#playlists ul").append($('<li>').append(link));
      });
    }
  });
}

function navLoadPlugins() {
  $.ajax({
    url: '/xScheduleQuery?Query=ListWebFolders&Parameters=Plugins',
    dataType: "json",
    success: function(response) {
      response.folders.forEach(function(folder) {
        var link = $('<a>').attr('href', pageUrl('plugin', folder)).text(folder).on('click', function(event) {
          if (!followPageLink(event, 'plugin', folder)) event.preventDefault();
        });
        $("#plugins ul").append($('<li>').append(link));
      });
    }
  });
}

function logout() {
  if (connectionLost()) {
    sayNotSent('Logout');
  } else if (socketAlive()) {
    socket.send('{"Type":"Login","Credential":"Log Out"}');
  } else {

    $.ajax({
      url: '/xScheduleLogin?Credential=logout',
      dataType: "json",
      success: function(response) {
        console.log(response);
        notification('Logged Out', 'success', '2');

      },
      error: function(error) {
        console.log("ERROR: " + error);
      }
    });
  }
}

// A playlist's Play button, with a menu of the other ways to play it
function playlistPlayButton(id) {
  return `<div class="btn-group">
                <button type="button" onclick="runCommand('Play specified playlist', 'id:` + id + `')" class="btn btn-info btn-xs" name="button">Play</button>
                <button type="button" class="btn btn-info btn-xs dropdown-toggle" data-toggle="dropdown" aria-haspopup="true" aria-expanded="false" title="More ways to play"><span class="caret"></span><span class="sr-only">More ways to play</span></button>
                <ul class="dropdown-menu dropdown-menu-right">
                  <li><a href="#" onclick="runCommand('Play specified playlist next', 'id:` + id + `'); return false;" title="Play when the current step finishes, then carry on">Play next</a></li>
                  <li><a href="#" onclick="runCommand('Play specified playlist now then resume', 'id:` + id + `'); return false;" title="Interrupt what is playing, and carry on with it afterwards">Play now, then resume</a></li>
                  <li><a href="#" onclick="runCommand('Play specified playlist now then restart interrupted step', 'id:` + id + `'); return false;" title="Interrupt what is playing, and start its step again afterwards">Play now, then restart the interrupted step</a></li>
                </ul>
              </div>`;
}

// The commands of a Play button, and what to say when xSchedule has carried one out: Playlists has no player to see it
var playedTexts = {
  'Play specified playlist': 'The playlist was started.',
  'Play specified playlist next': 'The playlist plays when the current step ends.',
  'Play specified playlist now then resume': 'The playlist was started. What it interrupted carries on afterwards.',
  'Play specified playlist now then restart interrupted step': 'The playlist was started. The step it interrupted starts again afterwards.'
};

function commandCarriedOut(name) {
  if (playedTexts[name] != undefined) {
    notification(playedTexts[name], 'success', '1');
  }
}

function runCommand(name, param, reference) {
  if (!connectionLost()) {
    sendCommand(name, param, reference);
  } else if (lostShown) {
    sayNotSent(name);
    updateStatus();
  } else {
    // a phone that just woke up has old news, but maybe a connection
    updateStatus(function() {
      sendCommand(name, param, reference);
    }, function() {
      sayNotSent(name);
    });
  }
}

function sendCommand(name, param, reference) {
  if (socketAlive()) {
    sendSocketCommand(name, param, reference);
  } else {
    var command = encodeURIComponent(name);
    if (param != undefined)
      command += '&Parameters=' + encodeURIComponent(param);
    if (commandNotAfter() != undefined)
      command += '&NotAfter=' + encodeURIComponent(commandNotAfter());

    $.ajax({
      url: '/xScheduleCommand?Command=' + command,
      timeout: CONNECTION_LOST_MS,
      success: function(response) {
        if (response.result == 'ok')
          commandCarriedOut(name);
        if (response.result == 'failed')
          notification('Failed: ' + response.message, 'danger', '0');
      },
      error: function() {
        sayNoAnswer(name);
      }
    });
  }
}

// "h:mm:ss.fff" or "m:ss.fff" to seconds
function timeToSeconds(time) {
  var seconds = 0;
  String(time || '').split('.')[0].split(':').forEach(function(part) {
    seconds = seconds * 60 + (parseInt(part, 10) || 0);
  });
  return seconds;
}

function findPercent(length, left) {
  var secLength = timeToSeconds(length);
  if (secLength <= 0) return "0%";
  var percent = (secLength - timeToSeconds(left)) / secLength * 100;
  return Math.round(percent) + "%";
}

// When the running schedule ends, for the button pages. The server sends no end while nothing plays.
function endTimeText(scheduleend) {
  return scheduleend == undefined || scheduleend == 'N/A' ? 'Not Scheduled' : 'End Time: ' + scheduleend;
}

// The page of a table with this row (counted from 0). All rows on one page is a length of -1.
function pageOfRow(row, rowsPerPage) {
  return rowsPerPage > 0 ? Math.floor(row / rowsPerPage) : 0;
}

// Escapes text from the server (playlist, step, button names ...) for use in HTML, including quoted attribute values.
// Not enough for text inside a JavaScript string in an onclick attribute: pass such values with data- attributes.
function escapeHtml(text) {
  return String(text == undefined ? '' : text).replace(/[&<>"']/g, function(c) {
    return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c];
  });
}


// onStored is called only when the server has saved it
function storeKey(key, value, notificationLevel, onStored) {
  // written by cp16net so blame him.
  if (notificationLevel == undefined) {
    notificationLevel = "";
  }
  $.ajax({
    type: "POST",
    url: '/xScheduleStash?Command=Store&Key=' + key,
    data: value,
    success: function(response) {
      // the server also says so with status 200 when it could not save them
      if (response.result != 'ok') {
        notification("Saving failed: " + (response.message || response.result), "danger", '0');
        return;
      }
      notification("Settings Saved", "success", notificationLevel);
      if (onStored) onStored();
    },
    error: function(error) {
      notification("Saving failed: no answer from xSchedule", "danger", '0');
    }
  });
}

function retrieveKey(key, f) {
  // written by cp16net so blame him.
  $.ajax({
    type: "GET",
    url: '/xScheduleStash?Command=Retrieve&Key=' + key,
    success: f,
    error: f,
    // error: function(error) {
    //   console.log("ERROR: " + error);

  });
}

function notification(message, color, priority) {

  // priority   //
  // "" = always //
  // 1 = debug   //
  //console.log(uiSettings.notificationLevel);
  if (uiSettings == undefined || priority <= uiSettings.notificationLevel) {
    $.notify({
      // options: the message is shown as HTML, and often includes names or text from the server
      message: escapeHtml(message)
    }, {
      // settings
      type: color
    });
  }
}

function loadXyzzyData() {
  //matrix
  $.ajax({
    type: "GET",
    url: '/xScheduleQuery?Query=GetMatrices',
    success: function(response) {
      availableMatrices = response;
    }
  });

  $.ajax({
    type: "GET",
    url: '/xyzzy?c=highscore',
    success: function(response) {
      xyzzyHighScore = {
        "highscoreplayer": response.highscoreplayer,
        "highscore": response.highscore
      };
    }

  });
}

function loadXyzzy2Data() {
  $.ajax({
    type: "GET",
    url: '/xyzzy2?c=highscore',
    success: function(response) {
      xyzzy2HighScore = {
        "highscoreplayer": response.highscoreplayer,
        "highscore": response.highscore
      };
    }

  });
}

//Upercase First Letter of string
function jsUcfirst(string) {
  return string.charAt(0).toUpperCase() + string.slice(1);
}

//sleep
function sleep(time) {
  return new Promise((resolve) => setTimeout(resolve, time));
}

// a plugin page's script runs again on every visit and registers a new copy of its function, so one with the same
// name replaces the old one
function registerStatusFunction(fnStatus) {
	var same = fnStatus.name ? registeredForStatus.findIndex(function(f) { return f.name === fnStatus.name; }) : -1;
	if (same >= 0)
	{
		registeredForStatus[same] = fnStatus;
	}
	else if (!registeredForStatus.includes(fnStatus))
	{
		registeredForStatus.push(fnStatus);
	}
}

function OnStatus(item, index, arr) {
	item(this);
}

function callRegisteredForStatus(response) {
	registeredForStatus.forEach(OnStatus, response);
	pageStatusHandlers.forEach(OnStatus, response);
}
