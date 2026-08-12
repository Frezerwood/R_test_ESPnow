#ifndef CALIBRATION_PAGE_H
#define CALIBRATION_PAGE_H

#include <Arduino.h>

// Веб-интерфейс калибровки, хранящийся во флеш-памяти (PROGMEM)
const char CALIBRATION_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">

<title>Kinetic Wall Calibration</title>

<style>

body{
    margin:0;
    padding:20px;
    background:#121212;
    color:#eee;
    font-family:Arial,sans-serif;
}

h1{
    text-align:center;
    color:#00adb5;
    margin-bottom:25px;
}

.grid{
    display:grid;
    grid-template-columns:repeat(auto-fit,minmax(360px,1fr));
    gap:20px;
}

.slave{
    background:#1f1f1f;
    border-radius:12px;
    padding:18px;
    box-shadow:0 3px 10px rgba(0,0,0,.4);
}

.slave h2{
    margin-top:0;
    color:#00adb5;
    text-align:center;
}

.servo{
    background:#2a2a2a;
    border-radius:8px;
    padding:12px;
    margin-bottom:12px;
}

.header{
    display:flex;
    justify-content:space-between;
    margin-bottom:10px;
    font-weight:bold;
}

.value{
    color:#00adb5;
}

.row{
    display:flex;
    gap:6px;
    margin-bottom:8px;
}

.row button{
    flex:1;
}

button{

    border:none;
    border-radius:6px;
    padding:10px;

    color:white;
    font-size:15px;
    cursor:pointer;

}

.adjust{
    background:#555;
}

.adjust:hover{
    background:#666;
}

.apply{
    background:#1976d2;
}

.apply:hover{
    background:#1565c0;
}

.save{
    background:#43a047;
}

.save:hover{
    background:#2e7d32;
}

.saveAll{
    width:100%;
    margin-top:10px;
    background:#ff9800;
}

.saveAll:hover{
    background:#ef6c00;
}

.status{
    text-align:center;
    color:#9ccc65;
    font-size:13px;
    min-height:18px;
}

</style>

</head>

<body>

<h1>Kinetic Wall Calibration</h1>

<div id="grid" class="grid"></div>

<script>

const MIN_OFFSET=-15;
const MAX_OFFSET=15;
const BASE_ANGLE=90;

const offsets=[];

const grid=document.getElementById("grid");

for(let slave=0;slave<4;slave++)
{
    offsets[slave]=[0,0,0,0];

    let html="";

    html+=`<div class="slave">`;
    html+=`<h2>Slave ${slave}</h2>`;

    for(let servo=0;servo<4;servo++)
    {
        html+=`
        <div class="servo">

            <div class="header">
                <span>Servo ${servo}</span>
                <span id="value-${slave}-${servo}" class="value">0°</span>
            </div>

            <div class="row">

                <button class="adjust"
                    onclick="change(${slave},${servo},-5)">
                    -5
                </button>

                <button class="adjust"
                    onclick="change(${slave},${servo},-1)">
                    -1
                </button>

                <button class="adjust"
                    onclick="change(${slave},${servo},1)">
                    +1
                </button>

                <button class="adjust"
                    onclick="change(${slave},${servo},5)">
                    +5
                </button>

            </div>

            <div class="row">

                <button class="apply"
                    onclick="applyServo(${slave},${servo})">
                    Apply
                </button>

                <button class="save"
                    onclick="saveServo(${slave},${servo})">
                    Save
                </button>

            </div>

        </div>
        `;
    }

    html+=`
    <button
        class="saveAll"
        onclick="saveSlave(${slave})">

        Save All

    </button>

    <div
        id="status-${slave}"
        class="status">

    </div>

    </div>
    `;

    grid.innerHTML+=html;
}

async function loadCalibrationState()
{
    try
    {
        const response=await fetch("/api/calib/state");

        if(!response.ok)
            throw new Error("HTTP "+response.status);

        const angles=await response.json();

        for(let slave=0;slave<4;slave++)
        {
            for(let servo=0;servo<4;servo++)
            {
                offsets[slave][servo]=
                    angles[slave][servo]-BASE_ANGLE;

                update(slave,servo);
            }
        }
    }
    catch(error)
    {
        console.error(
            "Failed to load calibration state:",
            error
        );
    }
}

function update(slave,servo)
{
    let offset=offsets[slave][servo];
    let angle=BASE_ANGLE+offset;

    document.getElementById(
        `value-${slave}-${servo}`
    ).innerText=angle+"°";
}

function change(slave,servo,delta)
{
    offsets[slave][servo]+=delta;

    if(offsets[slave][servo]>MAX_OFFSET)
        offsets[slave][servo]=MAX_OFFSET;

    if(offsets[slave][servo]<MIN_OFFSET)
        offsets[slave][servo]=MIN_OFFSET;

    update(slave,servo);
}

function applyServo(slave,servo)
{
    fetch(`/api/calib?slave=${slave}&servo=${servo}&val=${offsets[slave][servo]}&cmd=0`);

    document.getElementById(
        "status-"+slave
    ).innerText=
        `Servo ${servo} applied`;
}

function saveServo(slave,servo)
{
    fetch(`/api/calib?slave=${slave}&servo=${servo}&cmd=1`);

    document.getElementById(
        "status-"+slave
    ).innerText=
        `Servo ${servo} saved`;
}

function saveSlave(slave)
{
    fetch(`/api/calib?slave=${slave}&cmd=2`);

    document.getElementById(
        "status-"+slave
    ).innerText=
        "All offsets saved";
}

loadCalibrationState();

</script>

</body>
</html>
)rawliteral";

#endif // CALIBRATION_PAGE_H