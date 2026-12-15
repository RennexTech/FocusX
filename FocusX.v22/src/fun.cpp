#include "fun.h"
#include <QRandomGenerator>
#include <QStringList>

static QString pick(const QStringList &l) { return l.at(int(QRandomGenerator::global()->bounded(l.size()))); }

QString Fun::joke() const {
    static const QStringList j = {
        "Why do programmers prefer dark mode? Because light attracts bugs.",
        "A SQL query walks into a bar, sees two tables and asks: \"Can I JOIN you?\"",
        "There are 10 types of people: those who understand binary and those who don't.",
        "\"It works on my machine.\" Then we'll ship your machine.",
        "Debugging: being the detective in a crime movie where you are also the murderer.",
        "I'd tell you a UDP joke, but you might not get it.",
        "!false. It's funny because it's true.",
        "Why did the developer go broke? He used up all his cache.",
        "How many programmers does it take to change a light bulb? None, that's a hardware problem.",
        "Python devs never get lost. They just have indentation issues.",
        "CSS is easy: just center a div. (3 hours later...)",
        "git commit -m \"fix\"  -  the sacred text of every dev.",
        "99 little bugs in the code. Take one down, patch it around. 127 little bugs in the code.",
        "Linux users don't die, they just segfault.",
        "Why was the JavaScript dev sad? He didn't Node how to Express himself.",
        "Django ORM: because writing raw SQL builds character, but not deadlines.",
        "I don't always test my code, but when I do, I do it in production.",
        "Assembly programmers aren't scary. They just MOV with intent.",
        "TCP joke: \"Want to hear a TCP joke?\" \"Yes, I'd like to hear a TCP joke.\" \"Here's a TCP joke.\" \"Got it, a TCP joke.\"",
        "My code doesn't have bugs, it has surprise features.",
        "Why do Java devs wear glasses? Because they can't C#.",
        "Ctrl+C, Ctrl+V: the true full stack.",
        "A programmer's partner says: \"Buy a loaf of bread, and if they have eggs, get a dozen.\" He comes back with 12 loaves.",
        "Stack Overflow is down. Nobody knows how to code anymore.",
        "Real programmers count from 0. Real sleepers count from 3am.",
        "The cloud is just someone else's computer with better marketing.",
        "I put a rubber duck on my desk. Now my bugs get fixed and nobody judges me.",
        "Why did the dev quit? He didn't get arrays.",
    };
    return pick(j);
}

QString Fun::tip() const {
    static const QStringList t = {
        "20-20-20: look at something 20 feet away for 20 seconds.",
        "Stand up. Roll your shoulders back ten times.",
        "Drink some water. Your brain will thank you.",
        "Unclench your jaw. Drop your shoulders. Breathe.",
        "Blink ten times, slowly. Your eyes are bone dry.",
        "Neck rolls: slow circles, five each way.",
        "Walk to a window and stare at the farthest thing you can see.",
        "Wrist stretch: palm out, fingers back, hold for 10 seconds each hand.",
        "Five deep belly breaths. In through the nose, out through the mouth.",
        "Reset your posture: feet flat, back tall, screen at eye level.",
        "Step outside for 2 minutes of fresh air if you can.",
        "Stand up and do 10 slow squats. Blood flow = brain flow.",
        "Close your eyes for 30 seconds and listen to the room.",
    };
    return pick(t);
}

QString Fun::line() const {
    static const QStringList l = {
        "STEP AWAY FROM THE BOX.", "YOUR KEYBOARD IS NOW A PAPERWEIGHT.", "BRAIN REBOOT IN PROGRESS...",
        "THE COMPUTER MISSES YOU, BUT I DO NOT CARE.", "GO STARE AT A TREE OR SOMETHING.",
        "ACCESS DENIED. REASON: YOU ARE TIRED.", "DRINK WATER. STRETCH. BLINK.",
        "THE BUGS WILL STILL BE THERE WHEN YOU GET BACK.", "git stash your brain for a minute.",
        "SLEEP MODE: ENGAGED (FOR YOUR EYES).", "NO ONE EVER SHIPPED FASTER BY NEVER BLINKING.",
    };
    return pick(l);
}

QString Fun::quote() const {
    static const QStringList q = {
        "One task. One tab. Ship it.", "Phone down. Headphones on. World off.",
        "Focus is a muscle. This is the gym.", "Deep work now, doomscroll never.",
        "Small commits, big momentum.", "Make it work. Make it right. Make it fast. In that order.",
        "Close the tabs. Open the editor.", "Future you is watching. Make them proud.",
    };
    return pick(q);
}

QVariantMap Fun::meme() const {
    struct M { const char *kind, *a, *b, *c, *d; };
    static const M m[] = {
        {"drake", "Opening 14 tabs \"for research\"", "One tab, one task", "", ""},
        {"drake", "Scrolling reels \"for 5 minutes\"", "A real break with real water", "", ""},
        {"drake", "Rewriting it from scratch", "Reading the error message", "", ""},
        {"drake", "Sleeping at 3am", "Sleep at 11, ship at 9", "", ""},
        {"drake", "Debugging with 40 print statements", "Using the debugger", "", ""},
        {"brain", "Writing code", "Writing tests", "Writing docs", "Deleting the code"},
        {"brain", "Googling it", "Stack Overflow", "Asking an AI", "Reading the docs"},
        {"brain", "Just 5 more minutes", "Just one more commit", "Just one more episode", "Taking the break"},
        {"classic", "ONE DOES NOT SIMPLY", "FIX ONE BUG", "", ""},
        {"classic", "IT WORKS", "DON'T TOUCH IT", "", ""},
        {"classic", "ME: I'LL START AT 9", "ME AT 9:01: ORGANIZES DESKTOP ICONS", "", ""},
        {"classic", "PROD IS DOWN", "AND I JUST WANTED A SNACK", "", ""},
        {"classic", "SENIOR DEV: IT'S A SIMPLE FIX", "ALSO SENIOR DEV: 3 DAYS LATER", "", ""},
    };
    const M &x = m[QRandomGenerator::global()->bounded(int(sizeof(m) / sizeof(m[0])))];
    return {{"kind", x.kind}, {"a", x.a}, {"b", x.b}, {"c", x.c}, {"d", x.d}};
}

QString Fun::duck(const QString &bug) const {
    static const QStringList r = {
        "Quack. Okay, and what did you expect it to do instead?",
        "Quack. Have you tried reading the error message out loud?",
        "Quack. Is it plugged in? (the code, I mean, is it saved?)",
        "Quack. Walk me through it line by line. I'll wait.",
        "Quack. That variable... are you SURE it's what you think it is?",
        "Quack. Sounds like an off-by-one. It's always an off-by-one.",
        "Quack. Did you restart it? Did you clear the cache? Did you drink water?",
        "Quack. I believe in you. The bug is probably a typo.",
    };
    if (bug.trimmed().isEmpty()) return "Quack? (Explain your bug to me.)";
    return pick(r);
}
