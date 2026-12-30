$(document).ready(function() {
loadModels();
// others may switch something on or off too
pageSetInterval(loadRanges, 3000);
$('#testColor').colorpicker();

if (getQueryVariable("args") == 'noheader'){
  $('#nav').css('display', 'none');
  $('#header').css('display', 'none');
  $('#footer').css('display', 'none');
}
});
testcolor = "white";
$( "#testColor" ).change(function() {
  testcolor = $( "#testColor" ).val();
});

// The ranges that are on, as "start channel,channels". They stay on, over the show too, until they are switched off.
function rangeKeys(response) {
  return (response.overlaychannels || []).map(function(range) {
    return range.startchannel + ',' + range.channels;
  });
}

// others: ranges that are not a model in the list, such as those set with the API
function rangesText(models, others) {
  if (models + others == 0) return 'Nothing is switched on.';
  var parts = [];
  if (models > 0) parts.push(models + (models == 1 ? ' model' : ' models'));
  if (others > 0) parts.push(others + (others == 1 ? ' other channel range' : ' other channel ranges'));
  return 'Switched on: ' + parts.join(' and ') + '. This stays on during the show, until you switch it off.';
}

function showRanges(response) {
  var on = rangeKeys(response);
  var models = 0;
  var others = on.slice();
  $('#testModels tr[data-range]').each(function() {
    var range = $(this).attr('data-range');
    var isOn = on.indexOf(range) >= 0;
    if (isOn) {
      models++;
      others = others.filter(function(other) { return other != range; });
    }
    $(this).children().eq(1).html(isOn ? '<span class="label label-primary">On</span>' : '');
  });
  $('#testRanges').text(rangesText(models, others.length));
  $('#testAllOff').prop('disabled', on.length == 0);
}

function loadRanges() {
  $.ajax({
    url: '/xScheduleQuery?Query=GetRangesSet',
    dataType: "json",
    success: onlyLatest('ranges', showRanges)
  });
}

// asks a moment later what is on now
function testCommand(name, param) {
  runCommand(name, param);
  setTimeout(loadRanges, 300);
}

// The models in the list that xLights writes, or none when there is no list: the answer then says "failed"
function modelsIn(answer) {
  try {
    var models = JSON.parse(answer).models;
    return Array.isArray(models) ? models : [];
  } catch (e) {
    return [];
  }
}

function loadModels() {
  $.ajax({
    type: "GET",
    url: '/xScheduleStash?Command=retrieve&Key=GetModels',
    dataType: "text",
    success: onlyLatest('models', function(response) {
      $('#testheadding').html("Test Mode (BETA)");
      var models = modelsIn(response);
      if (models.length == 0) {
        $("#testModels tbody").html('<tr><td colspan="3">There is no list of models in the show folder. xLights writes it when you save the layout.</td></tr>');
      }

      for (var i = 0; i < models.length; i++) {
        var row =
          `<tr data-range="` + escapeHtml(models[i].startchannel + ',' + models[i].channels) + `">
            <td>` + escapeHtml(models[i].name) +
          `</td>
          <td class="col-md-2">
          </td>
            <td class="col-md-2">

              <button type="button" onclick="testCommand('Set pixel range', '`+ models[i].startchannel + `,` + models[i].channels + `,white,')" class="btn btn-info btn-xs" name="button">On</button>
              <button type="button" onclick="setCustomColor('`+ models[i].startchannel + `','` + models[i].channels + `')" class="btn btn-info btn-xs" name="button">Color</button>
              <button type="button" onclick="testCommand('Set pixel range', '`+ models[i].startchannel + `,0,,')" class="btn btn-default btn-xs" name="button">Reset</button>
            </td>
          </tr>`;

        $("#testModels").append(row);
      }
      loadRanges();
    }),
    error: function() {
      notification('Could not load the models', 'danger', '0');
    }
  });
}
function setCustomColor(a,b){
  testCommand('Set pixel range', ''+ a +','+b+','+testcolor+',');
}
