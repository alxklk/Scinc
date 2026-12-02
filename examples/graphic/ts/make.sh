ffmpeg -stream_loop -1 -framerate 60 -i ts%05d.jpg \
       -t 300 \
       -c:v libx264 -crf 18 -preset medium -pix_fmt yuv420p \
       output.mp4
