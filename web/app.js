const input = document.getElementById("function");
const resultBox = document.getElementById("result");
const buttons = document.querySelectorAll("button[data-command]");
const diagram = document.getElementById("diagram");

function showResult(text)
{
    resultBox.textContent = text;
}

function setBusy(busy)
{
    buttons.forEach(function(b){b.disabled = busy;});
}

async function runCommand(command)
{
    const func = input.value.trim();
    if(!func)
    {
        showResult("Type a Boolean function first...");
        return;
    }
    setBusy(true);
    showResult("Running...");
    diagram.replaceChildren();   //to restart the diagram after each click

    try{
      const response = await fetch("/api/run", {
        method: "POST",
        headers: { "Content-Type": "application/json"},
        body: JSON.stringify({command: command, expression:func})
      });
      const data = await response.json();
      if(command == "dot" && data.ok)
      {
        const viz = await Viz.instance();
        const svg = viz.renderSVGElement(data.output);
        diagram.replaceChildren(svg);
        showResult(func);
      }
      else {
        showResult(data.output, data.ok? "": "error");
      }
      
    }
    catch(err){
      console.error(err);
      showResult("Can't reach the server.");
    }
    finally
    {
      setBusy(false);
    }
}

buttons.forEach(function(button)
{
    button.addEventListener("click", function() {
        runCommand(button.dataset.command);});
});