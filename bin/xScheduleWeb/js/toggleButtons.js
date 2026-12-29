function updateNavStatus() {
  checkLogInStatus();

  if (playingStatus.status == 'idle') {

    $('#random').attr('disabled', 'disabled');
    $('#steplooping').attr('disabled', 'disabled');
    $('#playlistlooping').attr('disabled', 'disabled');
  } else {
    $('#random').removeAttr("disabled");
    $('#steplooping').removeAttr("disabled");
    $('#playlistlooping').removeAttr("disabled");

    if (playingStatus['random'] == "false") {
      $('#random').attr('class',
        "btn btn-default glyphicon glyphicon-random");
    } else if (playingStatus['random'] == "true") {
      $('#random').attr('class',
        "btn btn-info glyphicon glyphicon-random");
    }
    if (playingStatus['steplooping'] == "false") {
      $('#steplooping').attr('class',
        "btn btn-default glyphicon glyphicon-repeat");
    } else if (playingStatus['steplooping'] == "true") {
      $('#steplooping').attr('class',
        "btn btn-info glyphicon glyphicon-repeat");
    }
    if (playingStatus['playlistlooping'] == "false") {
      $('#playlistlooping').attr('class',
        "btn btn-default glyphicon glyphicon-refresh");
    } else if (playingStatus['playlistlooping'] == "true") {
      $('#playlistlooping').attr('class',
        "btn btn-info glyphicon glyphicon-refresh");
    }
  }

  if (playingStatus['volume'] == "0") {
    $('#toggleMute').attr('class', "btn btn-danger glyphicon glyphicon-volume-off");
    $('#toggleMute').html("");
  } else if (playingStatus['volume'] > "0") {
    if (playingStatus['volume'] == 100) {
      $('#toggleMute').attr('class', "btn btn-success glyphicon glyphicon-volume-up");
      $('#toggleMute').html("");
    } else {
      $('#toggleMute').attr('class', "btn btn-success glyphicon glyphicon-volume-down");
      $('#toggleMute').html((0 + playingStatus['volume']).slice(-2));
    }

  }

  if (playingStatus['volume'] == "0") {
    $('#volumeMute').attr('class', "btn btn-danger glyphicon glyphicon-volume-off");
    $('#volumeMute').html("");
  } else if (playingStatus['volume'] > "0") {
    //display test
    if (playingStatus['volume'] == 100) {
      $('#volumeMute').attr('class', "btn btn-success glyphicon glyphicon-volume-up");
      $('#volumeMute').html("");
    } else {
      $('#volumeMute').attr('class', "btn btn-success glyphicon glyphicon-volume-down");
      $('#volumeMute').html((0 + playingStatus['volume']).slice(-2));
    }

  }

  if (playingStatus['brightness'] == "0") {
    $('#brightnessLevel').attr('class', "btn btn-danger glyphicon glyphicon-flash");
    $('#brightnessLevel').html("");
  } else if (playingStatus['brightness'] > "0") {
    //display test
    if (playingStatus['brightness'] == 100) {
      $('#brightnessLevel').attr('class', "btn btn-default glyphicon glyphicon-flash");
      $('#brightnessLevel').html("");
    } else {
      $('#brightnessLevel').attr('class', "btn btn-default glyphicon glyphicon-flash");
      $('#brightnessLevel').html((0 + playingStatus['brightness']).slice(-2));
    }

  }

  showLevel('volume', playingStatus['volume']);
  showLevel('brightness', playingStatus['brightness']);

  //output to lights
  if (playingStatus['outputtolights'] != undefined) {
    var lights = lightsState(playingStatus);
    $('#outputtolights').attr({ 'class': "btn glyphicon " + lights.classes, 'title': lights.title, 'aria-label': lights.title });
    setAlertText('#lightsOffText', lights.warning);
    $('#lightsOff').toggle(lights.warning != '');
  }
  $('#overlaysOn').toggle(playingStatus['overlays'] > 0 && currentPage == 'home');

  //update xlights version
  $("#version, #menuVersion").text(" " + playingStatus['version']);

  updateControllerStatus();


}

// How the eye button looks, and what a line on every page says while the lights are off by hand. Off is normal while
// nothing plays, so that is not red.
function lightsState(status) {
  var idle = status.status == 'idle';
  if (status.outputtolights == 'true') {
    return {
      classes: 'btn-success glyphicon-eye-open',
      title: status.autooutputtolights == 'false' && idle ? 'Lights: switched on by hand. Click for automatic.' : 'Lights: on. Click to switch them off.',
      warning: ''
    };
  }
  if (status.autooutputtolights == 'false') {
    return {
      classes: 'btn-danger glyphicon-eye-close',
      title: 'Lights: switched off by hand. Click to switch them on.',
      warning: 'The lights are switched off by hand. ' + (idle ? 'The next show will play dark.' : 'The show plays dark.')
    };
  }
  return {
    classes: (idle ? 'btn-default' : 'btn-danger') + ' glyphicon-eye-close',
    title: idle ? 'Lights: automatic, off until a show plays. Click to switch them on.' : 'Lights: off. Click to switch them on.',
    warning: ''
  };
}

// The volume and brightness buttons open a slider

// a level being dragged is not moved back by status updates until a moment after it is let go
var levelDragging = {};

// the button (it shows the level) and a drop-down holding a slider and anything extra
function levelControl(id, title, icon, key, extra) {
  return `<div class="btn-group level-control">` +
    `<button id="${id}" title="${title}" type="button" class="btn btn-default glyphicon ${icon}" data-toggle="dropdown"></button>` +
    `<div class="dropdown-menu dropdown-menu-right level-menu">` +
    `<label for="${key}Slider">${title} <span id="${key}Value"></span></label>` +
    `<input type="range" id="${key}Slider" min="0" max="100" step="1">` +
    extra +
    `</div></div>`;
}

// sends the level while the slider moves (at most every 200 ms) and when it is let go
function wireLevelSlider(key, command) {
  var slider = $('#' + key + 'Slider');
  var lastSent = 0;
  var pending;
  function send() {
    lastSent = Date.now();
    runCommand(command, slider.val());
  }
  // taps inside the drop-down must not close it
  slider.closest('.level-menu').on('click', function(e) {
    e.stopPropagation();
  });
  slider.on('input', function() {
    levelDragging[key] = true;
    $('#' + key + 'Value').text(slider.val() + '%');
    clearTimeout(pending);
    var wait = 200 - (Date.now() - lastSent);
    if (wait <= 0) {
      send();
    } else {
      pending = setTimeout(send, wait);
    }
  }).on('change', function() {
    clearTimeout(pending);
    send();
    setTimeout(function() {
      levelDragging[key] = false;
    }, 1500);
  });
}

// shows the playing status on a slider
function showLevel(key, value) {
  if (value == undefined || $('#' + key + 'Slider').length == 0) return;
  if (!levelDragging[key]) {
    $('#' + key + 'Slider').val(value);
    $('#' + key + 'Value').text(value + '%');
  }
}
