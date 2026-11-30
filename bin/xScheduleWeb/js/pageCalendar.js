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
    success: function(response) {
      var today = calendarISO(new Date());
      var html = '';
      for (var i = 0; i < response.nights.length; i++) {
        var n = response.nights[i];
        if (i % 7 == 0) html += '<tr>';
        var inMonth = parseInt(n.date.substr(5, 2), 10) == calendarMonth.getMonth() + 1;
        var classes = (inMonth ? '' : 'calendar-other') + (n.date == today ? ' info' : '');
        html += '<td class="' + classes + '"><strong>' + parseInt(n.date.substr(8, 2), 10) + '</strong>';
        if (n.overlap) {
          html += ' <span class="glyphicon glyphicon-exclamation-sign text-danger" title="Schedules of the same priority overlap: the one that starts first plays"></span>';
        }
        if (n.holidays != '') {
          html += ' <small class="text-info">' + calendarEscape(n.holidays) + '</small>';
        }
        for (var s = 0; s < n.schedules.length; s++) {
          var sc = n.schedules[s];
          var runs = sc.enabled && !sc.skipped;
          var tip = sc.name + ' (' + sc.playlist + ', priority ' + sc.priority + ')\n' + sc.start.substr(11) + ' - ' + sc.end.substr(11) +
                    (sc.skipped ? '\nSkipped this night' : '') + (!sc.enabled ? '\nInactive' : '');
          var label = calendarEscape(sc.start.substr(11) + ' ' + sc.name);
          html += '<div class="calendar-schedule' + (runs ? '' : ' text-muted') + '" title="' + calendarEscape(tip) + '">' +
                  (sc.skipped ? '<s>' + label + '</s>' : label) + '</div>';
        }
        html += '</td>';
        if (i % 7 == 6) html += '</tr>';
      }
      $('#calendarBody').html(html);
    },
    error: function() {
      $('#calendarBody').html('<tr><td colspan="7">The calendar could not be loaded.</td></tr>');
    }
  });
}
