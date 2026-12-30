$("#volume").slider();
$("#volume").on("slide", function(slideEvt) {
  $("#volumeSliderVal").text(slideEvt.value);
});
$("#brightness").slider();
$("#brightness").on("slide", function(slideEvt) {
  $("#brightnessSliderVal").text(slideEvt.value);
  console.log(slideEvt.value);
});
$(document).ready(function() {
  // redraw when a new status arrives (about once a second), only while this page is shown
  pageOnStatus(checkForUpdate);
  checkForUpdate();
  // while nothing plays the status stays the same when a schedule is changed, so ask what comes next
  pageSetInterval(function() {
    if (playingStatus.status == 'idle' && !document.hidden) {
      dashboardLoadStatus();
      populateTableIdle(true);
    }
  }, 10000);

  if (/Android|webOS|iPhone|iPad|iPod|BlackBerry/i.test(navigator.userAgent)) {
    $('#sideNav').html("");
  }
  populateSideBar();

});

var oldPlayingStatus = '';
var shownRestartButton = '';
var shownPlaylists = '';

function checkForUpdate() {
  //update Clock begining
  $('#homeTimeContainer').text(playingStatus.time);

  // a different playlist started without going through idle
  if (playingStatus.status != 'idle' && oldPlayingStatus.status == playingStatus.status &&
      oldPlayingStatus.playlistid != playingStatus.playlistid) {
    populateTablePlaying();
  }

  if (oldPlayingStatus.status != playingStatus.status) {
    //status changed redraw page
    if (playingStatus.status == 'idle') {
      populateTableIdle(false);
      $("#controlButtonContainer").html("");
      shownRestartButton = '';
    } else if (playingStatus.status == 'playing') {
      if (oldPlayingStatus.status != 'paused') {
        populateTablePlaying();
      }
      showPlayerControls(false);
    } else if (playingStatus.status == 'paused') {
      if ($("#playlistItems").html() == undefined) {
        populateTablePlaying();
      }
      showPlayerControls(true);
    }
    dashboardLoadStatus();
  }

  if (playingStatus.status == 'playing' || playingStatus.status == 'paused') {
    //update "Playing status" box
    dashboardLoadStatus();
    updatePlayerToggles();

    if (oldPlayingStatus.stepid != playingStatus.stepid || oldPlayingStatus.nextstepid != playingStatus.nextstepid) {
      markSteps(oldPlayingStatus.stepid != playingStatus.stepid);
    }
  }
  oldPlayingStatus = playingStatus;
}

// Marks the playing step and the next one, and shows the table's page with the playing step when that changed.
// The table holds the rows of its other pages itself, so they are not in the document.
function markSteps(showPage) {
  if (!$.fn.DataTable.isDataTable('#tableSteps')) return;
  var table = $('#tableSteps').DataTable();
  $(table.rows().nodes()).removeClass('success warning');
  $(table.row('#table' + playingStatus.nextstepid).node()).addClass('warning');
  var playing = table.row('#table' + playingStatus.stepid);
  $(playing.node()).removeClass('warning').addClass('success');

  // -1 when a search hides it
  var row = table.rows({ search: 'applied' }).indexes().indexOf(playing.index());
  if (showPage && row >= 0) {
    table.page(pageOfRow(row, table.page.len())).draw('page');
  }
}

// The buttons under the playing step: previous, pause / resume, stop, next, and shuffle and loop
function showPlayerControls(paused) {
  function button(command, icon, title, id) {
    return `<button type="button" onclick="runCommand('` + command + `')" class="btn btn-default btn-lg"` + (id ? ` id="` + id + `"` : ``) +
      ` title="` + title + `" aria-label="` + title + `"><span class="glyphicon ` + icon + `" aria-hidden="true"></span></button>\n`;
  }
  function toggle(command, key, icon, label, title) {
    return `<button type="button" onclick="runCommand('` + command + `')" class="btn btn-default" data-player-toggle="` + key + `" aria-pressed="false" title="` + title + `">` +
      `<span class="glyphicon ` + icon + `" aria-hidden="true"></span> ` + label + `</button>\n`;
  }
  $("#controlButtonContainer").html(
    `<div class="player-controls">` +
    button('Prior step in current playlist', 'glyphicon-backward', 'Previous step') +
    button('Pause', paused ? 'glyphicon-play' : 'glyphicon-pause', paused ? 'Resume' : 'Pause', 'buttonPlayPause') +
    button('Stop all now', 'glyphicon-stop', 'Stop All') +
    button('Next step in current playlist', 'glyphicon-forward', 'Next step') +
    `</div><div class="player-controls">` +
    toggle('Toggle current playlist random', 'random', 'glyphicon-random', 'Shuffle', 'Play the steps of the playlist in random order') +
    toggle('Toggle current playlist loop', 'playlistlooping', 'glyphicon-refresh', 'Loop playlist', 'Start the playlist again when it ends') +
    toggle('Toggle loop current step', 'steplooping', 'glyphicon-repeat', 'Loop step', 'Repeat the current step') +
    `</div>`);
}

// shows which of shuffle and loop are on
function updatePlayerToggles() {
  $('[data-player-toggle]').each(function() {
    var on = playingStatus[$(this).attr('data-player-toggle')] == 'true';
    $(this).toggleClass('btn-info', on).toggleClass('btn-default', !on).attr('aria-pressed', on);
  });
}

function dashboardLoadStatus() {

  if (playingStatus.status == "idle") {
    //Populate Idle Page
    $.ajax({
      url: '/xScheduleQuery?Query=GetNextScheduledPlayList',
      dataType: "json",
      success: onlyLatest('homeNext', function(response) {
        if (playingStatus.status != 'idle') return;
        var restartButton = '';
        if (response.start == "Never") {
          var notPlaying = '<p><center>Show Not Running!</center></p>';
          $('#currentStep').html(notPlaying);
        } else {

          var awaitingSchedule = `
          <p><h2>Schedule: ` + escapeHtml(response.schedulename) + `</h2></p
          <p><h4>Playlist: ` + escapeHtml(response.playlistname) + `</h4></p>
          <p>Schedule Start: ` + escapeHtml(response.start) + `</p>
          <p>Time End: ` + escapeHtml(response.end) + `</p>
          </p>

          `;
          $('#currentStep').html(awaitingSchedule);

          if (response.start == "NOW!") {
            restartButton = `<hr><p><b>Looks like your schedule should be running, please restart!</b></p><button onclick="runCommand('Restart playlist schedules','id:` + response.playlistid + `')" class="btn btn-warning glyphicon glyphicon-triangle-right" title='Back' type="button">Restart</button>`;
          }
        }
        if (restartButton != shownRestartButton) {
          $("#controlButtonContainer").html(restartButton);
          shownRestartButton = restartButton;
        }
      })
    });


  } else {
    //playing

    var currentPlaylist =
      `<span class="icon"><i class="icon-file"></i></span><h5>Playlist: ` +
      escapeHtml(playingStatus.playlist) + `</h5>`
    var Playing = `
    <h3>` + escapeHtml(playingStatus.step) + `</h3><h5>Duration: ` + escapeHtml(playingStatus.length.split(".")[0]) + `</h5>
      <div class="progress">
  <div class="progress-bar" style="width: ` + findPercent(playingStatus.length, playingStatus.left) + `;"></div>
</div>
<div class="player-times">
  <span>Elapsed <strong>` + escapeHtml(playingStatus.position.split(".")[0]) + `</strong></span>
  <span>Remaining <strong>` + escapeHtml(playingStatus.left.split(".")[0]) + `</strong></span>
</div>
<h4>Next: ` + escapeHtml(playingStatus.nextstep) + `</h4>
      `;

    $("#currentStep").html(Playing);
    //Set bar
    // $("#currentPlaylistLoadingBar").css("width", findPercent(
    //   playingStatus
    //   .length.split(".")[0], playingStatus.left.split(".")[0]));
    //updatePlaylistSteps(playingStatus.playlist, playingStatus.step);
  }
}



// onlyChanges: leaves the list, with its search and page, as it is when nothing in it is new
function populateTableIdle(onlyChanges) {
  if (!onlyChanges) shownPlaylists = '';

  $.ajax({
    url: '/xScheduleQuery?Query=GetPlayLists',
    dataType: "json",
    success: onlyLatest('homeList', function(response) {
      var playlists = JSON.stringify(response.playlists);
      if (onlyChanges && playlists == shownPlaylists) return;
      shownPlaylists = playlists;
      populatePlaylistBox('playlists', 'Available Playlists');

      for (var i = 0; i < response.playlists.length; i++) {


        var idle =
          `<tr id='table` + response.playlists[i].id + `'>
                <td class="col-md-8">` + escapeHtml(response.playlists[i].name) + `</td>
                <td class="col-md-3">` + escapeHtml(response.playlists[i].nextscheduled) + `</td>
                <td class="col-md-1">` + escapeHtml(response.playlists[i].length.split(".")[0]) + `</td>
                <td class="col-md-2">
                  ` + playlistPlayButton(response.playlists[i].id) + `
                  <button type="button" data-view-playlist="` + escapeHtml(response.playlists[i].name) + `" class="btn btn-default btn-xs" title='More info' name="button">View</button>
                </td>
             </tr>`;
        $("#playlistItems").append(idle);
      }

      // load Table Logic


      $('#tablePlaylists').dataTable({
        "ordering": false,
        "searching": response.playlists.length > 10,
      });


    })
  });
}

function populateTablePlaying() {

  var playlistid = playingStatus.playlistid;
  $.ajax({
    // by id: the server can't take a name with "&" in a URL
    url: '/xScheduleQuery?Query=GetPlayListSteps&Parameters=' + encodeURIComponent('id:' + playlistid),
    dataType: "json",
    success: onlyLatest('homeList', function(response) {

	  if (playingStatus.scheduleend == 'N/A') {
	    populatePlaylistBox('steps', escapeHtml(playingStatus.playlist) + ': ');
	  }
	  else {
	    populatePlaylistBox('steps', escapeHtml(playingStatus.playlist + ': until ' + playingStatus.scheduleend));
	  }
	  
      for (var i = 0; i < response.steps.length; i++) {
        var playing =
          `<tr id='table` + response.steps[i].id + `'>
              <td class="col-md-8">` + escapeHtml(response.steps[i].name) + `</td>
              <td class="col-md-1">` + escapeHtml(response.steps[i].length.split(".")[0]) + `</td>
              <td class="col-md-2">
                  <button type="button" onclick="runCommand('Play playlist starting at step', 'id:` + playlistid + `,id:` + response.steps[i].id + `')" class="btn btn-info btn-xs " name="button" title="Jump to this step">Play</button>
              </td>
           </tr>`;
        $("#playlistItems").append(playing);
      }

      // load Table Logic
      $('#tableSteps').dataTable({
        "ordering": false,
        "searching": response.steps.length > 10,
      });
      // the status that marks these usually came before the table did
      markSteps(true);


    })
  });
}

var statusTable = '';

function populatePlaylistBox(type, title) {

  var playlists =
    `<div class="panel panel-default">
      <div class="panel-heading main-color-bg">
        <h3 id="currentPlaylist" id="playlistTableTitle" class="panel-title">` + title + `</h3>
      </div>
      <div class="panel-body">
        <table id="tablePlaylists" class="table table-striped table-hover  table-bordered">
          <thead>
            <tr>
              <th class="col-md-8">Name</th>
              <th class="col-md-3">Schedule</th>
              <th class="col-md-1">Length</th>
              <th class="col-md-2">Actions</th>
            </tr>
          </thead>
          <tbody id="playlistItems">
          </tbody>
          </table>
      </div>
    </div>`;

  var steps =
    `<div class="panel panel-default">
        <div class="panel-heading main-color-bg">
          <h3 id="currentPlaylist" id="playlistTableTitle" class="panel-title">` + title + `</h3>
        </div>
        <div class="panel-body">
          <table id="tableSteps" class="table table-striped table-hover  table-bordered">
            <thead>
              <tr>
                <th class="col-md-8">Name</th>
                <th class="col-md-1">Length</th>
                <th class="col-md-2">Actions</th>
              </tr>
            </thead>
            <tbody id="playlistItems">
            </tbody>
            </table>
        </div>
      </div>`;
  if (type == 'playlists') {
    $("#playlistsTable").html(playlists);
  } else if (type == 'steps') {
    $("#playlistsTable").html(steps);
  }

}

// View button of a playlist: the name is passed in an attribute, so quotes in it can't break the handler
$('#playlistsTable').on('click', '[data-view-playlist]', function() {
  updatePage('page', 'playlists', $(this).attr('data-view-playlist'));
});
