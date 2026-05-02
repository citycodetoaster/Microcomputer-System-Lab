const express = require("express");
const app = express();

// simple route

app.use(express.static('./public'));

app.get("/index", (req, res) =>{
	controlLED(req.query.LED, req.query.POWER)
	res.send("Successfully Requested")
});

function controlLED(LED, POWER){
	let child_process = require("child_process");

	let process = child_process.execFile('sudo',[
	"./C++/gpio", LED, POWER
	]);
	process.stdout.on('data', (data) => {
		console.log(`stdout: ${data}`);
	});
	process.stdout.on('data', (data) => {
		console.error(`stderr: ${data}`);
	});
}

// set port, listen for requests
const PORT = process.env.PORT || 8080;
app.listen(PORT, () => {
	console.log(`Server is running on port ${PORT}.`);
});
