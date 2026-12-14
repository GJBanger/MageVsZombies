"""Generate original mono PCM sources for the courtyard. No sample libraries."""
from math import sin, cos, exp, pi, tanh, sqrt
from random import Random
from pathlib import Path
from array import array
import wave

R = 32000
out = Path(__file__).parent
rng = Random(501)
tau = 2*pi

def synth(name, duration):
    data = []
    phase = low = mid = slow = click = 0.
    filters = [[0.,0.] for _ in range(3)]
    def resonate(j, x, f, width):
        a,b = filters[j]
        r = exp(-pi*width/R)
        y = x*(1-r) + 2*r*cos(tau*f/R)*a-r*r*b
        filters[j] = y,a
        return y
    for i in range(round(duration*R)):
        t = i/R
        u = t/duration
        noise = rng.uniform(-1,1)
        low += .028*(noise-low)
        slow += .009*(noise-slow)
        mid += .23*(noise-mid)
        hiss = mid-low
        if name == 'Roar':
            # Uneven glottal pulses through three moving resonances.
            jaw = sin(pi*u)**.65
            phase += tau*(58+51*jaw+6*sin(27*t)+2*sin(86*t)+low*44)/R
            throat = (max(0,sin(phase))**6)*(1+.47*sin(phase*.5)+.19*sin(phase*.25))+.18*hiss
            y = .32*sin(phase)+.44*sin(phase*.5)+.6*low
            for j,(f,w,g) in enumerate([(330+230*jaw,115,1.3),(730+440*jaw,190,1.6),(1800,360,1.4)]):
                y += g*resonate(j,throat,f,w)
            y = tanh(y*1.6)*jaw*(.87+.13*sin(39*t))
        elif name == 'Claw':
            y = (resonate(0,noise,550+1850*(1-u)**2,520)+.18*hiss)*sin(pi*u)**2
        elif name == 'Impact':
            y = (low*4+.55*sin(tau*(74*t+2*(1-exp(-44*t)))))*exp(-17*t)+hiss*exp(-49*t)
        elif name == 'Fire':
            y = (3*low+.65*hiss+resonate(0,noise,180+800*u,160))*sin(pi*u)**.8*exp(-2*u)
        elif name == 'Blast':
            y = tanh(7*slow+low+sin(tau*(41*t+3*(1-exp(-18*t))))*.6)*exp(-4*u)+hiss*exp(-14*u)
        elif name == 'Ice':
            y = hiss*exp(-4*u)
            for k,f in enumerate((1318,1976,2637,3520,3951,5274,2960,2349)):
                a = t-.032*k
                if a>0: y += .18*sin(tau*f*a)*exp(-6*a)*min(1,a*350)
        elif name == 'Wave':
            y = sum(sin(tau*f*t)*exp(-t*(1.4+.42*k))/(1+k*.6) for k,f in enumerate((146.83,147.5,220,294,437,611,851,1285)))
        elif name == 'Death':
            phase += tau*(115-69*u+4*sin(19*t))/R
            y = (sin(phase)+.55*sin(phase*1.501)+3*low)*sin(pi*u)**.45*exp(-2*u)
        else:
            if rng.random()<.00075: click=rng.uniform(.25,1)
            click *= .993
            y = (slow*2+resonate(0,noise,430+130*sin(.93*t),120)*.55)*(.65+.2*sin(t*1.82)+.12*sin(t*.71))+click*(hiss+.5*low)
        data.append(y*min(1,t*260,(duration-t)*25))
    if name=='Courtyard':
        n=R
        data=[data[-n+i]*(1-i/n)+data[i]*i/n for i in range(n)]+data[n:-n]
    gain=24500/max(map(abs,data))
    with wave.open(str(out/(name+'.wav')),'wb') as w:
        w.setparams((1,2,R,0,'NONE',''))
        w.writeframes(array('h',(int(y*gain) for y in data)).tobytes())

for pair in zip('Roar Claw Impact Fire Blast Ice Wave Death Courtyard'.split(),(1.48,.29,.39,.66,1.3,1.12,2.1,1.95,15)):
    synth(*pair)

