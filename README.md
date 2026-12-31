# Wheelie Timer

an esp-32 embedded project that displays how long you wheelie. a little hard to track progress when you wheelie, so here is a prototype for a solution to that.

- hardware: latest KiCad design
(will write more about how it works when I have time! currently busy with finals)

 <p align="center">
    <img src="./images/front_render.jpeg" alt="front render of the board" width="250">
    <img src="./images/back_render.jpeg" alt="back render of the board" width="250">
    <img src="./images/board_physical.jpeg" alt="board assembly, battery diode had wrong polarity" width="300">
  </p>

![alt text](./images/WheelieTimer.svg "Schematic diagram")

- firmware: firmware files
right now contains debugging and terminal-output programs. a comprehensive guide on how to use it is supplied via an ai generated readme. A a brief note, I do almost all of my work on the terminal through vim and CLI apps. I advise you make scripts in ~/.bash_aliases called in ~/.bashrc to lighten the workload. Additionally, I had initially installed and ran arduino-cli via an appimage, so if you see a strange path to the arduino-cli appimage just replace that with only arduino-cli given you have it installed via a reputable package manager or installation package.

![alt text](./images/wheelie_detection.gif "wheelie dection")

- enclosure: enclosure STL files

![alt text](./images/Enclosure_Fusion.jpeg "enclosure (fusion)")
 <p align="center">
    <img src="./images/bike.jpeg" alt="full enclosure mounted on my bike" width="500">
    <img src="./images/top_case.gif" alt="top case magnetic latch (i'm proud of this one)" width="325">
  </p>

Note: display is not yet fully functional, assembly issue
