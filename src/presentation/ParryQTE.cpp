#include "ParryQTE.h"
#include "platform/TimedInput.h"
#include "platform/TerminalDisplay.h"
#include "audio/CombatFeedback.h"
#include <chrono>
#include <cctype>
#include <algorithm>
#include <iostream>

namespace {
using Clock = std::chrono::steady_clock;
using Style = TerminalDisplay::Style;
int Elapsed(Clock::time_point start) {
    return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - start).count());
}

struct FocusView {
    // The entire QTE uses one fixed, centered three-line canvas. Nothing
    // competes with the target key or bar. The bar is two characters high.
    int width, left, top;
    explicit FocusView(TerminalDisplay::Size size):
        width(std::clamp(size.columns-4,4,56)),
        left(std::max(0,(size.columns-width-2)/2)),
        top(std::max(0,(size.rows-3)/2)){}
    void Label(std::string text,Style style) const {
        const int room=width+2;
        if(static_cast<int>(text.size())>room)text.resize(room);
        const int pad=(room-static_cast<int>(text.size()))/2;
        TerminalDisplay::MoveCursorTo(left,top);
        TerminalDisplay::SetStyle(style);
        std::cout << std::string(pad,' ') << text
            << std::string(room-pad-text.size(),' ');
    }
    void Bar(int filled,Style fill,char symbol='#',int gap=0) const {
        filled=std::clamp(filled,0,width);
        for(int row=1;row<=2;++row){
            TerminalDisplay::MoveCursorTo(left,top+row);
            TerminalDisplay::SetStyle(Style::Dim);std::cout << '|';
            TerminalDisplay::SetStyle(fill);
            if(gap){
                const int half=(width-gap)/2;
                std::cout << std::string(half,symbol) << std::string(gap,' ')
                    << std::string(width-gap-half,symbol);
            }else{
                std::cout << std::string(filled,symbol);
                TerminalDisplay::SetStyle(Style::Dim);
                std::cout << std::string(width-filled,'.');
            }
            TerminalDisplay::SetStyle(Style::Dim);std::cout << '|';
        }
        TerminalDisplay::SetStyle(Style::Default);std::cout.flush();
    }
    void Windup(char lane,int filled) const {
        Label("[ "+std::string(1,lane)+" ]",Style::Impact);
        Bar(filled,Style::Cue);
    }
    void Impact(char lane,bool late=false) const {
        Label(late?"[ "+std::string(1,lane)+" ]":">>> "+std::string(1,lane)+" <<<",late?Style::Block:Style::Impact);
        Bar(width,late?Style::Block:Style::Impact,'=');
    }
    void Feedback(DefenseCueGrade grade,bool accent,const char* missLabel) const {
        if(grade==DefenseCueGrade::Perfect){
            Label("<< PARRY! >>",Style::Perfect);
            Bar(width,Style::Perfect,accent?'*':'+');
        }else if(grade==DefenseCueGrade::Block){
            Label("[ BLOCK ]",Style::Block);
            Bar(width/2,Style::Block,'=');
        }else{
            Label(missLabel,Style::Miss);
            Bar(width,Style::Miss,'X',std::min(width-2,accent?8:4));
        }
    }
    void Silence()const{
        for(int row=0;row<3;++row){
            TerminalDisplay::MoveCursorTo(left,top+row);
            TerminalDisplay::SetStyle(Style::Default);
            std::cout<<std::string(width+2,' ');
        }
        std::cout.flush();
    }
};

// Absolute deadline: stray input never advances or resets the choreography.
ParryPress ReadRelease(const ParryBeat& beat,Clock::time_point release,const FocusView& view){
    bool late=false;
    while(Elapsed(release)<=beat.blockMs){
        const int elapsed=Elapsed(release);
        if(beat.perfectStartMs>0&&elapsed<beat.perfectStartMs)
            view.Windup(beat.lane,elapsed*view.width/beat.perfectStartMs);
        else if(beat.perfectStartMs>0&&elapsed<beat.perfectStartMs+12)
            view.Impact(beat.lane);
        if(!late&&elapsed>beat.perfectMs){view.Impact(beat.lane,true);late=true;}
        const int left=beat.blockMs-Elapsed(release);
        const int key=TimedInput::WaitForKey(std::max(0,std::min(left,8)));
        if(key&&DefenseRules::IsValidLane(static_cast<char>(key)))
            return {static_cast<char>(key),Elapsed(release)};
    }
    return {};
}
void Drain(int ms){
    const auto start=Clock::now();
    while(Elapsed(start)<ms)
        TimedInput::WaitForKey(std::max(0,std::min(8,ms-Elapsed(start))));
    TimedInput::Flush();
}
}

namespace ParryQTE {
ParryOutcome Run(const ParryChallenge& challenge) {
    if(challenge.beats.empty()||!TimedInput::IsRealtimeSupported())return {};
    struct CursorGuard{
        CursorGuard(){TimedInput::BeginSession();TerminalDisplay::SetCursorVisible(false);}
        ~CursorGuard(){TimedInput::Flush();TimedInput::EndSession();TerminalDisplay::SetStyle(Style::Default);
            TerminalDisplay::ClearImmediately();TerminalDisplay::SetCursorVisible(true);}
    } guard;
    TimedInput::Flush();
    TerminalDisplay::ClearImmediately();
    const FocusView view(TerminalDisplay::GetSize());
    std::vector<DefenseCueGrade> grades;
    if(challenge.readyMs>0){
        view.Windup(challenge.beats.front().lane,0);
        TimedInput::SynchronizeDisplay();
        Drain(challenge.readyMs);
    }
    for(const auto& beat:challenge.beats){
        if(beat.hushBeforeMs>0){
            view.Silence();TimedInput::SynchronizeDisplay();Drain(beat.hushBeforeMs);
        }
        view.Windup(beat.lane,0);TimedInput::SynchronizeDisplay();
        const auto start=Clock::now();
        ParryPress first{};
        bool committedEarly=false;
        int lastFrame=0,lastFill=0;
        while(Elapsed(start)<beat.windupMs){
            const int elapsed=Elapsed(start);
            if(elapsed-lastFrame>=16){
                const int fill=ParryRules::Telegraph(beat,elapsed,view.width).filled;
                if(fill!=lastFill){view.Windup(beat.lane,fill);lastFill=fill;}
                lastFrame=elapsed;
            }
            const int key=TimedInput::WaitForKey(std::max(0,std::min(8,beat.windupMs-Elapsed(start))));
            if(!committedEarly&&key&&DefenseRules::IsValidLane(static_cast<char>(key))){
                committedEarly=true;first={static_cast<char>(key),-1};
            }
        }
        if(beat.perfectStartMs>0)view.Windup(beat.lane,0);else view.Impact(beat.lane);
        TimedInput::SynchronizeDisplay();
        const auto release=Clock::now();
        if(!committedEarly)first=ReadRelease(beat,release,view);
        const auto grade=ParryRules::Grade(beat,first);
        grades.push_back(grade);
        // Feedback has immediate onset, a distinct silhouette/tint and one-shot
        // percussion. Its pulse settles without changing the next beat's timing.
        const auto resolved=Clock::now();
        const char* missLabel=committedEarly?"MISS - EARLY":
            first.key&&grade==DefenseCueGrade::Miss?"MISS - WRONG KEY":"!! MISS !!";
        // An expired correct key is a timing miss, not a wrong-key diagnosis.
        if(first.key&&std::toupper(static_cast<unsigned char>(first.key))==beat.lane&&!committedEarly)
            missLabel="!! MISS !!";
        view.Feedback(grade,true,missLabel);TimedInput::SynchronizeDisplay();
        CombatFeedback::Play(grade);
        const int feedbackDeadline=beat.blockMs+challenge.recoveryMs;
        bool settled=false;
        while(Elapsed(release)<feedbackDeadline){
            if(!settled&&Elapsed(resolved)>=90){view.Feedback(grade,false,missLabel);settled=true;}
            TimedInput::WaitForKey(std::max(0,std::min(8,feedbackDeadline-Elapsed(release))));
        }
        TimedInput::Flush();
    }
    return ParryRules::Resolve(challenge,grades);
}
}
