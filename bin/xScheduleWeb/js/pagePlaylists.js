$(document).ready(function() {
  if (getQueryVariable("args") == false) {
    playlistsLoadPlaylists();
    pageOnStatus(markPlayingPlaylist);
  } else {
    playlistsLoadPlaylistsSteps(getQueryVariable("args"));
  }
  populateSideBar();

});

function playlistsLoadPlaylists() {
  $.ajax({
    url: '/xScheduleQuery?Query=GetPlayLists&Parameters=',
    dataType: "json",
    success: onlyLatest('playlists', function(response) {

      $('#currentPlaylist').html("Available Playlists");

      $("#playlistStatus tr").remove();
      for (var i = 0; i < response.playlists.length; i++) {
        var activeclass = "";
        var notPlaying =
          `<tr data-playlist-id="` + escapeHtml(response.playlists[i].id) + `">
            <td>` + escapeHtml(response.playlists[i].name) +
          `</td>
            <td class="col-md-2">` + escapeHtml(response.playlists[i].length.split(
            ".")[0]) +
          `</td>
            <td class="col-md-2">
              ` + playlistPlayButton(response.playlists[i].id) + `
              <button type="button" data-view-playlist="` + escapeHtml(response.playlists[i].name) + `" class="btn btn-default btn-xs" name="button">View</button>
            </td>
          </tr>`;

        $("#playlist").append(notPlaying);
      }
      // all of them on one page, with a search box when there are many
      if (response.playlists.length > 10) {
        $('#playlist').dataTable({
          "ordering": false,
          "paging": false,
          "info": false,
        });
      }
      markPlayingPlaylist();
    })
  });
}

// Shows which playlist plays, so that Play has a visible result
function markPlayingPlaylist() {
  var shown = $('#playlist tr[data-playlist-id]');
  shown.removeClass('success').find('.playing-mark').remove();
  if (playingStatus.status == 'playing' || playingStatus.status == 'paused') {
    shown.filter(function() {
      return $(this).attr('data-playlist-id') == playingStatus.playlistid;
    }).addClass('success').children().first().append(' <span class="label label-primary playing-mark">' +
      (playingStatus.status == 'paused' ? 'Paused' : 'Playing') + '</span>');
  }
}

// The playlist is passed to the server by id: the server can't take a name with "&" in a URL, and "Play playlist
// starting at step" splits its parameter at commas, which a name can contain
var playlistsShownId;

function playlistsLoadPlaylistsSteps(playlist, currentStep) {
  $.ajax({
    url: '/xScheduleQuery?Query=GetPlayLists',
    dataType: "json",
    success: onlyLatest('playlists', function(lists) {
      var found = lists.playlists.find(function(p) {
        return p.name == playlist;
      });
      if (found == undefined) {
        notification("Playlist '" + playlist + "' not found.", 'danger', '0');
        return;
      }
      playlistsShownId = found.id;
      $.ajax({
        url: '/xScheduleQuery?Query=GetPlayListSteps&Parameters=' + encodeURIComponent('id:' + found.id),
        dataType: "json",
        success: onlyLatest('playlistSteps', function(response) {
          playlistsShowSteps(playlist, response);
        })
      });
    })
  });
}

function playlistsShowSteps(playlist, response) {
  var controls = `
      <span style="float:right;">
      <button type="button" onclick="updatePage('page','playlists')" class="btn btn-info btn-xs" name="button" title="Back to All Playlists">Back</button>
      </span>`;

  $('#currentPlaylist').html("Playlist: " + escapeHtml(playlist) + controls);

  $("#playlistStatus tr").remove();
  for (var i = 0; i < response.steps.length; i++) {
    var activeclass = "";
    var notPlaying =
      `<tr>
            <td>` + escapeHtml(response.steps[i].name) +
      `</td>
            <td class="col-md-2">` + escapeHtml(response.steps[i].length.split(
        ".")[0]) +
      `</td>
            <td class="col-md-2">
              <button type="button" data-start-step="` + escapeHtml(response.steps[i].id) + `" class="btn btn-info btn-xs" name="button" title="Play playlist starting at this step">Play</button>
            </td>
          </tr>`;

    $("#playlist").append(notPlaying);
  }
  $('#playlist').dataTable({
    "ordering": false,
    "searching": response.steps.length > 10,
  });
}

// The playlist name is passed in an attribute, so quotes in it can't break the handler
$('#playlist').on('click', '[data-view-playlist]', function() {
  updatePage('page', 'playlists', $(this).attr('data-view-playlist'));
});

$('#playlist').on('click', '[data-start-step]', function() {
  runCommand('Play playlist starting at step', 'id:' + playlistsShownId + ',id:' + $(this).attr('data-start-step'));
  updatePage('page', 'home');
});
