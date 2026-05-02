// LED 控制
document.getElementById("ledForm").addEventListener("submit", async (e) => {
	e.preventDefault();
	const formData = new FormData(e.target);
	const params = new URLSearchParams(formData);

	const res = await fetch("/led", { method: "POST", body: params });
	const data = await res.json();

	// 更新狀態
	for (let i = 1; i <= 4; i++) {
		document.getElementById(`led${i}_state`).innerText = `LED${i} ${data[`led${i}`]}`;
	}
});

// 閃爍模式
document.getElementById("shineForm").addEventListener("submit", async (e) => {
	e.preventDefault();
	const formData = new FormData(e.target);
	const params = new URLSearchParams(formData);

	const res = await fetch("/shine", { method: "POST", body: params });
	const data = await res.json();

	document.getElementById("shine_state").innerText = `Mode_Shine_Times: ${data.shine}`;
});
