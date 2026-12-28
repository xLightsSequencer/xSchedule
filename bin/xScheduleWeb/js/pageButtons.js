$(document).ready(function() {
  populateSideBar();
  loadUserButtons();
});

// the colours a button can have in xSchedule, as Bootstrap button classes
var userButtonClasses = {
  "blue": "btn-primary",
  "green": "btn-success",
  "cyan": "btn-info",
  "orange": "btn-warning",
  "red": "btn-danger"
};

function loadUserButtons() {
  $.ajax({
    url: '/xScheduleQuery?Query=GetButtons',
    dataType: "json",
    success: function(response) {
      if (response.result == 'failed') {
        notification('Failed: ' + response.message, 'danger', '0');
        return;
      }
      var buttons = response.buttons || [];
      var guests = false;
      var html = '';
      buttons.forEach(function(button) {
        var label = String(button.label);
        var guest = label.startsWith('GB_');
        if (guest) {
          guests = true;
          label = label.substring(3);
        }
        html += '<button type="button" data-press-button="' + escapeHtml(button.id) + '" class="btn ' + (userButtonClasses[button.color] || 'btn-default') + '">' +
          escapeHtml(label) + (guest ? ' <span class="badge">Guest</span>' : '') + '</button>';
      });
      $('#userButtons').html(html || '<p>No buttons are set up. Add them in xSchedule under Edit, Options, Buttons.</p>');
      $('#guestButtonsNote').toggle(guests);
    },
    error: function() {
      notification('Could not load the buttons', 'danger', '0');
    }
  });
}

$('#userButtons').on('click', '[data-press-button]', function() {
  runCommand('PressButton', 'id:' + $(this).attr('data-press-button'));
});
