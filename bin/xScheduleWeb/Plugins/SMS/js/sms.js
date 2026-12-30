var pausedSMS = false;

$(document).ready(function() {
	loadSMSData();
	// stopped when another page is shown
	pageSetInterval(function(){loadSMSData();}, 5000);

	if (getQueryVariable("args") == 'noheader'){
	  $('#nav').css('display', 'none');
	  $('#header').css('display', 'none');
	  $('#footer').css('display', 'none');
	}
})

function loadSMSData(){
	
  if (pausedSMS) return;
	
  if (socketAlive()) {
    socket.send('{"Type":"xSMSDaemon","Command":"GetSMSQueue", "Reference":"populateSMS"}');
  }else{
    $.ajax({
      url: '/xSMSDaemon?Command=GetSMSQueue&Reference=populateSMS',
      success: function(response) {
        populateSMS(response);
      },
      error: function(request) {
        // the server doesn't know the address without the plugin
        populateSMS({ result: 'failed', message: request.status == 404 ? 'plugin not running' : 'no answer from xSchedule' });
      }
    });
  }
}

function AMR(response)
{
  console.log(response);	
  unansweredCommands = unansweredCommands.filter(function(name) { return name != 'Allow' && name != 'Suppress'; });
  loadSMSData();
}

function AllowMessage(message, allow, id)
{
  var all = "y";
  if (!allow) all = "n";
  var name = allow ? 'Allow' : 'Suppress';
  if (connectionLost()) {
    sayNotSent(name);
  } else if (socketAlive()) {
	var msg = '{"Type":"xSMSDaemon","Command":"ModerateSMS", "Reference":"AMR", "Data":"'+all+',' + message.substring(0, 40)+'"}';
	//console.log(msg);
	//console.log(msg.length);
    socket.send(msg);
    unansweredCommands.push(name);
	
	if (pausedSMS)
	{
		var but = "#mod" + id;
		$(but).attr('class', 'btn-filled-amber');
		if (allow)
		{
			$(but).text('Suppress');
			$(but).attr('onclick', 'AllowMessage("'+message+'", false, '+id+')');
		}
		else
		{
			$(but).text('Allow');
			$(but).attr('onclick', 'AllowMessage("'+message+'", true, '+id+')');
		}
	}
  }else{
    $.ajax({
      type: "POST",
      url: '/xSMSDaemon?Command=ModerateSMS&Reference=AMR',
      data: all + ',' + message.substring(0, 40),
      success: function(response) {
        if (response.result == 'ok')
		  loadSMSData();
        if (response.result == 'failed')
          notification('Failed: ' + response.message, 'danger', '0');
      },
      error: function(response) {
        sayNoAnswer(name);
      }
    });
  }
}

function smsProblemText(response) {
  if (response.result != 'failed') return '';
  if (/not running/.test(response.message)) return 'The SMS plugin is not running. Start it in the Plugins menu of xSchedule.';
  return 'The messages could not be loaded: ' + response.message;
}

// The queue is asked for every 5 seconds, so a failure is one line on the page and not a new message each time
function populateSMS(response){
  //console.log(response);
  var problem = smsProblemText(response);
  $('#smsproblem').toggle(problem != '').text(problem);
  $('#smstable').toggle(problem == '');
  $("#smstable tr.smsrow").remove();

  if (response.messages != undefined)
  {
	  for (var i = 0; i < response.messages.length; i++) {
		var disp = "";
		if (response.messages[i].displayed == "true")
		{
			disp = " smsdisplayed";
		}
		var tr = "<tr class='smsrow" + disp + "'>" +
				 "<td class='smstime'>" + escapeHtml(response.messages[i].timestamp) + "</td>" +
				 "<td class='smsstatus'>" + escapeHtml(response.messages[i].status) + "</td>";
		if (response.messages[i].moderatedok != "disabled")
		{
			if (response.messages[i].moderatedok == "true")
			{
				tr += '<td class="smsallow"><button id="mod'+i+'" class="btn-filled-red" onclick="AllowMessage(\''+response.messages[i].id+'\', false, '+i+')">Suppress</button></td>';
			}
			else
			{
				tr += '<td class="smsallow"><button id="mod'+i+'" class="btn-filled-green" onclick="AllowMessage(\''+response.messages[i].id+'\', true, '+i+')">Allow</button></td>';
			}
		}
		// the message is text sent in by anyone, never HTML
		tr += "<td class='smsmessage'>" + escapeHtml(response.messages[i].message) + "</td>";

		tr += "</tr>";
		//console.log(tr);
		$('#smstable').append(tr);
	  }
	  // there are more messages than fit in the answer
	  if (response.notlisted != undefined)
	  {
		$('#smstable').append("<tr class='smsrow'><td colspan='4'>" + escapeHtml(response.notlisted) + (response.notlisted == 1 ? " more message is" : " more messages are") + " not shown here.</td></tr>");
	  }
  }
}

populateSMS.showsFailure = true;

function pauseSMS(pause)
{
	if (pause)
	{
		$('#pause_button').attr('onclick', 'pauseSMS(false)');
		$('#pause_button').text('Paused');
		$('#pause_button').attr('class', 'btn-filled-red');
		pausedSMS = true;
	}
	else
	{
		$('#pause_button').attr('onclick', 'pauseSMS(true)');
		$('#pause_button').text('Updating');
		$('#pause_button').attr('class', 'btn-filled-green');
		pausedSMS = false;
		loadSMSData();
	}
}
