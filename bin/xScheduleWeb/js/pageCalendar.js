// The Calendar page: a month of nights and the schedules that start each one (the GetCalendar query)

var calendarMonth = new Date();
calendarMonth.setDate(1);

$(document).ready(function() {
  populateSideBar();
  var days = '';
  var names = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
  for (var i = 0; i < 7; i++) {
    days += '<th class="text-center">' + names[i] + '</th>';
  }
  $('#calendarDays').html(days);
  calendarLoad();
});

function calendarEscape(text) {
  return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&#39;');
}

function calendarISO(d) {
  return d.getFullYear() + '-' + ('0' + (d.getMonth() + 1)).slice(-2) + '-' + ('0' + d.getDate()).slice(-2);
}

function calendarMove(months) {
  calendarMonth.setMonth(calendarMonth.getMonth() + months);
  calendarLoad();
}

function calendarToday() {
  calendarMonth = new Date();
  calendarMonth.setDate(1);
  calendarLoad();
}

function calendarLoad() {
  // six weeks from the Sunday on or before the 1st
  var first = new Date(calendarMonth.getFullYear(), calendarMonth.getMonth(), 1);
  first.setDate(first.getDate() - first.getDay());
  var last = new Date(first.getFullYear(), first.getMonth(), first.getDate() + 41);
  var parameters = calendarISO(first) + ',' + calendarISO(last) + ($('#calendarInactive').prop('checked') ? ',inactive' : '');
  $('#calendarTitle').html(calendarEscape(calendarMonth.toLocaleDateString(undefined, { month: 'long', year: 'numeric' })));

  $.ajax({
    url: '/xScheduleQuery?Query=GetCalendar&Parameters=' + encodeURIComponent(parameters),
    dataType: "json",
    success: onlyLatest('calendar', function(response) {
      if (response.nights == undefined) {
        calendarFailed();
        return;
      }
      var today = calendarISO(new Date());
      var html = '';
      for (var i = 0; i < response.nights.length; i++) {
        var n = response.nights[i];
        if (i % 7 == 0) html += '<tr>';
        var inMonth = parseInt(n.date.substr(5, 2), 10) == calendarMonth.getMonth() + 1;
        var classes = (inMonth ? '' : 'calendar-other') + (n.date == today ? ' info' : '');
        html += '<td class="calendar-night ' + classes + '" data-night="' + n.date + '" title="Click to see what plays"><strong>' + parseInt(n.date.substr(8, 2), 10) + '</strong>';
        if (n.overlap) {
          html += ' <span class="glyphicon glyphicon-exclamation-sign text-danger" title="Schedules of the same priority overlap: the one that starts first plays"></span>';
        }
        if (n.holidays != '') {
          html += ' <small class="text-info calendar-holiday">' + calendarEscape(n.holidays) + '</small>';
        }
        for (var s = 0; s < n.schedules.length; s++) {
          var sc = n.schedules[s];
          var runs = sc.enabled && !sc.skipped;
          var tip = sc.name + ' (' + sc.playlist + ', priority ' + sc.priority + ')\n' + sc.start.substr(11) + ' - ' + sc.end.substr(11) +
                    (sc.skipped ? '\nSkipped this night' : '') + (!sc.enabled ? '\nInactive' : '');
          var label = calendarEscape(sc.start.substr(11)) + '<span class="calendar-name"> ' + calendarEscape(sc.name) + '</span>';
          html += '<div class="calendar-schedule' + (runs ? '' : ' text-muted') + '" title="' + calendarEscape(tip) + '">' +
                  (sc.skipped ? '<s>' + label + '</s>' : label) + '</div>';
        }
        html += '</td>';
        if (i % 7 == 6) html += '</tr>';
      }
      $('#calendarBody').html(html);
      $('#calendarBody td.calendar-night').on('click', function() {
        calendarOpenNight($(this).attr('data-night'));
      });
    }),
    error: onlyLatest('calendarError', calendarFailed)
  });
}

function calendarFailed() {
  $('#calendarBody').html('<tr><td colspan="7">The calendar could not be loaded.</td></tr>');
}

// a night step by step, with its timing findings (the GetNightPlan query)
function calendarOpenNight(night) {
  var parts = night.split('-');
  var date = new Date(parseInt(parts[0], 10), parseInt(parts[1], 10) - 1, parseInt(parts[2], 10));
  var title = date.toLocaleDateString(undefined, { weekday: 'long', year: 'numeric', month: 'long', day: 'numeric' });
  $('#calendarNightTitle').text(title);
  $('#calendarNightFindings').html('');
  $('#calendarNightPlays').html('<tr><td colspan="5">Loading...</td></tr>');
  $('#calendarNight').modal('show');

  $.ajax({
    url: '/xScheduleQuery?Query=GetNightPlan&Parameters=' + encodeURIComponent(night),
    dataType: "json",
    success: onlyLatest('night', function(response) {
      if (response.plays == undefined) {
        nightFailed();
        return;
      }
      if (response.holidays != '') {
        $('#calendarNightTitle').text(title + ' - ' + response.holidays);
      }
      var time = function(t) {
        return t.substr(11);
      };
      var findings = '';
      for (var i = 0; i < response.findings.length; i++) {
        var f = response.findings[i];
        findings += '<li>' + calendarEscape(time(f.at).substr(0, 5) + '  ' + f.text) + '</li>';
      }
      $('#calendarNightFindings').html(findings == '' ? '' : '<div class="alert alert-warning"><ul class="list-unstyled">' + findings + '</ul></div>');

      var rows = '';
      for (var i = 0; i < response.plays.length; i++) {
        var p = response.plays[i];
        if (p.kind == 'dark') {
          rows += '<tr class="text-muted"><td>' + time(p.start) + '</td><td>' + time(p.end) + '</td><td></td><td>(nothing playing)</td><td>' +
                  calendarEscape(p.note) + '</td></tr>';
        } else {
          rows += '<tr><td>' + time(p.start) + '</td><td>' + time(p.end) + '</td><td title="' + calendarEscape(p.playlist) + '">' +
                  calendarEscape(p.schedule) + '</td><td>' + calendarEscape(p.step) + '</td><td>' + calendarEscape(p.note) + '</td></tr>';
        }
      }
      if (response.truncated) {
        rows += '<tr><td>...</td><td colspan="4">Only the first ' + response.plays.length + ' steps are shown</td></tr>';
      }
      if (response.plays.length == 0) {
        for (var i = 0; i < response.skipped.length; i++) {
          rows += '<tr><td></td><td></td><td>' + calendarEscape(response.skipped[i]) + '</td><td></td><td>Skipped this night</td></tr>';
        }
        if (response.skipped.length == 0) {
          rows += '<tr><td colspan="5">No schedule plays this night</td></tr>';
        }
      }
      $('#calendarNightPlays').html(rows);
    }),
    error: onlyLatest('nightError', nightFailed)
  });
}

function nightFailed() {
  $('#calendarNightPlays').html('<tr><td colspan="5">The night could not be loaded.</td></tr>');
}
