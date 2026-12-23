"""Run after make. Check changes on one live C++ sampler."""
import subprocess
import statistics
import time

def check():
    with subprocess.Popen(["./taskmanager","--stream"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) as proc:
        try:
            for ms in (500,1000,2000):
                proc.stdin.write(str(ms//500))
                proc.stdin.flush()
                stamps=[]
                while len(stamps)<4:
                    raw=proc.stdout.readline()
                    assert raw, "sampler stopped"
                    if raw.startswith(f"INTERVAL\t{ms}\t"):
                        stamps.append(time.monotonic())
                median=statistics.median(b-a for a,b in zip(stamps, stamps[1:]))
                print(ms,round(median*1000,1),flush=True)
                assert abs(median*1000-ms)<150
        finally:
            proc.terminate()
if __name__=="__main__":
    check()
