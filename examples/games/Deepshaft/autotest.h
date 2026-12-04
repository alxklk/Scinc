// autotest.h: a bot that plays Deepshaft through, for testing. Built in only
// when AUTOTEST is defined, as autotest.cpp does (GOD makes it unkillable,
// BOTWATCH plays in real time to watch):
//   Scinc autotest.cpp
// It walks the shortest way (breadth-first over the cells) to the weapons,
// then the keys, then the exit switch; opens doors on the way; turns to and
// shoots whatever creature it can see. Time runs in fixed 1/60 s steps as
// fast as the machine goes. For each level it prints the time, kills, damage
// taken and deaths; a level it can't finish in 10 minutes is a failure.
#ifndef AUTOTEST_H
#define AUTOTEST_H

#ifdef BOTWATCH
int botWatch=1;      // play in real time, every frame drawn, with sound
#else
int botWatch=0;
#endif
int bflow[MC];
int bq[MC];
float botStuckT=0;
float botLastX=0;
float botLastY=0;
float botJig=0;
int botDamage=0;
int botFail=0;

int PlayerPass(int c)
{
	int d=cellD[c];
	if(decor[c]==1)return 0;
	if(d==0)
	{
		if(cellT[c]<0)return 1;
		return 0;
	}
	if(d==1)return 1;
	if(d==2)return hasRed;
	if(d==3)return hasBlue;
	if(dOpen[c]>0)return 1;
	return 0;
}

// steps from every cell to the goal cells marked 0 in bflow
void BotFlow()
{
	int head=0;
	int tail=0;
	for(int c=0;c<MC;c++)
	{
		if(bflow[c]==0)
		{
			bq[tail]=c;
			tail++;
		}
	}
	while(head<tail)
	{
		int c=bq[head];
		head++;
		int x=c%MW;
		int y=c/MW;
		for(int d=0;d<4;d++)
		{
			int nx=x;
			int ny=y;
			if(d==0)nx++;
			if(d==1)nx--;
			if(d==2)ny++;
			if(d==3)ny--;
			if(nx<0||ny<0||nx>=MW||ny>=MW)continue;
			int n=ny*MW+nx;
			if(bflow[n]>=0)continue;
			if(PlayerPass(n)==0)continue;
			bflow[n]=bflow[c]+1;
			bq[tail]=n;
			tail++;
		}
	}
}

// the goal: 1 an item to fetch, 2 the exit switch, 0 none reachable
int BotGoals()
{
	for(int c=0;c<MC;c++)bflow[c]=-1;
	int pc=int(py)*MW+int(px);
	// items worth a detour, in order
	for(int pass=0;pass<3;pass++)
	{
		int any=0;
		for(int j=0;j<nE;j++)
		{
			if(eOn[j]==0)continue;
			int k=eK[j];
			int want=0;
			if(pass==0&&(k==K_SHOTGUN||k==K_RIFLE))want=1;
			if(pass==1&&(k==K_REDKEY||k==K_BLUEKEY))want=1;
			if(pass==2&&((k==K_MED&&hp<100)||(k==K_VIAL&&hp<150)||(k==K_SHELLS&&shells<50)||(k==K_BULLETS&&bullets<200)||(k==K_ARMOR&&armor<100)))want=1;
			if(want==1)
			{
				bflow[int(eY[j])*MW+int(eX[j])]=0;
				any=1;
			}
		}
		if(any==1)
		{
			BotFlow();
			if(bflow[pc]>=0)return 1;
			for(int c=0;c<MC;c++)bflow[c]=-1;
		}
	}
	// the floor cells beside the exit switch
	for(int c=0;c<MC;c++)
	{
		if(cellT[c]!=X_EXIT)continue;
		int x=c%MW;
		int y=c/MW;
		for(int d=0;d<4;d++)
		{
			int nx=x;
			int ny=y;
			if(d==0)nx++;
			if(d==1)nx--;
			if(d==2)ny++;
			if(d==3)ny--;
			if(nx<0||ny<0||nx>=MW||ny>=MW)continue;
			int n=ny*MW+nx;
			if(cellT[n]<0&&cellD[n]==0)bflow[n]=0;
		}
	}
	BotFlow();
	if(bflow[pc]>=0)return 2;
	return 0;
}

float AngDiff(float a, float b)
{
	float d=a-b;
	while(d>3.14159265)d-=6.2831853;
	while(d<-3.14159265)d+=6.2831853;
	return d;
}

// turns toward angle a at the keyboard's rate; the remaining difference
float TurnTo(float a)
{
	float d=AngDiff(a,ang);
	float mx=3.4*dt;
	if(d>mx)SetAngle(ang+mx);
	else if(d<-mx)SetAngle(ang-mx);
	else SetAngle(a);
	return AngDiff(a,ang);
}

void BotControl()
{
	if(hp<botLastHp)botDamage+=botLastHp-hp;
	botLastHp=hp;
	// fight: the nearest creature in sight
	int tgt=-1;
	float td=14;
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0||eK[j]>K_BRUTE||eSt[j]>=ST_DIE)continue;
		float vx=eX[j]-px;
		float vy=eY[j]-py;
		float d=sqrt(vx*vx+vy*vy);
		if(d<td&&LOS(px,py,eX[j],eY[j])==1)
		{
			td=d;
			tgt=j;
		}
	}
	if(bullets==0&&shells==0)tgt=-1;   // nothing to shoot with: fetch ammo
	if(tgt>=0)
	{
		int want=0;
		if(own[2]==1&&bullets>0)want=2;
		if(own[1]==1&&shells>0&&td<5)want=1;
		if(want!=curW&&switchT<=0)SelectWeapon(want);
		float d=TurnTo(atan2(eY[tgt]-py,eX[tgt]-px));
		if(d<0.06&&d>-0.06)Fire();
		return;
	}
	int goal=BotGoals();
	if(goal==0)return;
	int pc=int(py)*MW+int(px);
	if(goal==2&&bflow[pc]==0)
	{
		// at the switch: face it and use it
		int x=pc%MW;
		int y=pc/MW;
		float a=0;
		if(cellT[pc+1]==X_EXIT)a=0;
		if(cellT[pc-1]==X_EXIT)a=3.14159265;
		if(y<MW-1&&cellT[pc+MW]==X_EXIT)a=1.5707963;
		if(y>0&&cellT[pc-MW]==X_EXIT)a=-1.5707963;
		float d=TurnTo(a);
		if(d<0.05&&d>-0.05&&exitT<=0)Use();
		return;
	}
	if(goal==1&&bflow[pc]==0)
	{
		// in the item's cell: walk onto it
		for(int j=0;j<nE;j++)
		{
			if(eOn[j]==0||eK[j]<K_MED||eK[j]>K_RIFLE)continue;
			if(int(eY[j])*MW+int(eX[j])!=pc)continue;
			float d=TurnTo(atan2(eY[j]-py,eX[j]-px));
			if(d<0.6&&d>-0.6)MovePlayer(dx*3.2*dt,dy*3.2*dt);
			return;
		}
	}
	// the next cell down the steps
	int x=pc%MW;
	int y=pc/MW;
	int best=-1;
	int bf=bflow[pc];
	for(int d=0;d<4;d++)
	{
		int nx=x;
		int ny=y;
		if(d==0)nx++;
		if(d==1)nx--;
		if(d==2)ny++;
		if(d==3)ny--;
		int n=ny*MW+nx;
		if(bflow[n]>=0&&bflow[n]<bf)
		{
			bf=bflow[n];
			best=n;
		}
	}
	if(best<0)return;
	float tx=(best%MW)+0.5;
	float ty=(best/MW)+0.5;
	float d=TurnTo(atan2(ty-py,tx-px));
	if(cellD[best]>0&&dOpen[best]<0.95)
	{
		if(dState[best]==0&&d<0.3&&d>-0.3)Use();
		return;
	}
	if(d<0.6&&d>-0.6)
	{
		float sp=3.2*dt;
		float jx=0;
		float jy=0;
		if(botJig>0)
		{
			botJig-=dt;
			jx=-dy*sp*0.8;
			jy=dx*sp*0.8;
		}
		MovePlayer(dx*sp+jx,dy*sp+jy);
	}
	botStuckT+=dt;
	if(botStuckT>2)
	{
		float mx=px-botLastX;
		float my=py-botLastY;
		if(mx*mx+my*my<0.04)botJig=0.5;
		botStuckT=0;
		botLastX=px;
		botLastY=py;
	}
}

void BotReport()
{
	int sec=int(levelTime);
	printf("  %s: %s in %d:%02d, kills %d/%d, items %d/%d, secrets %d/%d, damage taken %d, deaths %d; leaves with health %d, armour %d, bullets %d, shells %d\n",
		LevelName(level),"done",sec/60,sec%60,kills,totalKills,items,totalItems,secrets,totalSecrets,botDamage,botDeaths,hp,armor,bullets,shells);
	fflush(stdout);
}

#endif
