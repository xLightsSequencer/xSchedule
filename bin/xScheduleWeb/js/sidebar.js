function populateSideBar() {

        // phones have the tabs at the bottom instead
        var sidebar1 = `
        <div class="list-group hidden-xs">
        <div class="list-group-item active main-color-bg"><span class="glyphicon glyphicon-cog" aria-hidden="true"></span> Navigation </div>
        <a href="index.html?page=home" onclick="return followPageLink(event, 'page', 'home')" class="list-group-item"><span class="glyphicon glyphicon-list-alt" aria-hidden="true"></span>  Home </a>
        <a href="index.html?page=playlists" onclick="return followPageLink(event, 'page', 'playlists')" class="list-group-item"><span class="glyphicon glyphicon-list-alt" aria-hidden="true"></span>  Playlists </a>
        <a href="index.html?page=calendar" onclick="return followPageLink(event, 'page', 'calendar')" class="list-group-item"><span class="glyphicon glyphicon-calendar" aria-hidden="true"></span>  Calendar </a>
        <a href="index.html?page=buttons" onclick="return followPageLink(event, 'page', 'buttons')" class="list-group-item"><span class="glyphicon glyphicon-th-large" aria-hidden="true"></span>  Buttons </a>
        <a href="index.html?page=settings" onclick="return followPageLink(event, 'page', 'settings')" class="list-group-item"><span class="glyphicon glyphicon-user" aria-hidden="true"></span>  Settings </a>
        </div>
        `;
        $('#sideBar1').html(sidebar1);

    var sidebar2 = `
    <div class="list-group">
      <div class="list-group-item active main-color-bg" data-toggle="collapse" data-target="#controllerStatusCollapse" style="cursor: pointer;">
        <span class="glyphicon glyphicon-sort" aria-hidden="true"></span> Controller Status
        <span class="glyphicon glyphicon-chevron-down pull-right" aria-hidden="true"></span>
      </div>
      <div id="controllerStatusCollapse" class="collapse in">
        <table class="table table-sm table-dark">
          <tbody id="controllerStatusTable">
          </tbody>
        </table>
      </div>
    </div>
   `;
    $('#sideBar2').html(sidebar2);

    $('#controllerStatusCollapse').on('show.bs.collapse', function () {
        $(this).prev().find('.glyphicon.pull-right').removeClass('glyphicon-chevron-down').addClass('glyphicon-chevron-up');
    });
    $('#controllerStatusCollapse').on('hide.bs.collapse', function () {
        $(this).prev().find('.glyphicon.pull-right').removeClass('glyphicon-chevron-up').addClass('glyphicon-chevron-down');
    });

    // the page was just loaded, so fill in the table it has now
    lastControllerStatus = '';
    updateControllerStatus();

  }


//update controller status

var lastControllerStatus = '';

// Called with each status update: redraws the table only when the ping results change
function updateControllerStatus(){
  var pings = playingStatus.pingstatus;
  if (!Array.isArray(pings)) return;
  var key = JSON.stringify(pings);
  if (key == lastControllerStatus) return;
  lastControllerStatus = key;

  //clear old data
  $('#controllerStatusTable').html("");

  //update new status
  for (var i = 0; i < pings.length; i++) {
    var statusColor;
    var textColor;
    if (pings[i].result == "Unavailable"){ statusColor = '#ff9800'; textColor = '#000'; }
    if (pings[i].result == "Failed"){ statusColor = '#ff0000'; textColor = '#000'; }
    if (pings[i].result == "Ok"){ statusColor = '#00ff0a'; textColor = '#000'; }
    if (pings[i].result == "Unknown"){ statusColor = '#ffd600'; textColor = '#000'; }
    var controller =
    `
    <tr class="bg-primary" style="background-color: `+statusColor+`; color:`+textColor+`;">
      <th data-original-title="222" data-container="body" data-toggle="tooltip" data-placement="bottom" class="matrisHeader">`+escapeHtml(pings[i].controller)+` - `+escapeHtml(pings[i].result)+`</th>
    </tr>
    `;
    $('#controllerStatusTable').append(controller);
  }
}
