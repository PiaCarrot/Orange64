// The city lots share the existing nurse, PC and shop transactions.
// Customers and the things they can inspect belong to this room only.
static bool kinnow_service(Adventure *a,Game *g,int room,int id,bool bg) {
    const char *speaker=NULL,*line;
    if(!bg && id==1 &&
       (room==ROOM_KINNOW_MART || room==ROOM_KINNOW_SKATE || room==ROOM_KINNOW_MAIL)) {
        mart_open(a,g,room);
        return true;
    }
    switch(room) {
    case ROOM_KINNOW_CENTER:
        if(bg || id<2)return false;
        if(id==2) {
            speaker="Sailor";
            line="My Machop gets seasick until we leave the pier. Then I'm the one who turns green!";
        } else {
            speaker="Lass";
            line="I came to see the Showboat. My Jigglypuff thinks we're here to audition!";
        }
        break;
    case ROOM_KINNOW_MART:
        if(bg)return false;
        if(id==2) {
            speaker="Fisher";
            line="I pack my tackle box first. Then I fill every last pocket with Poké Balls.";
        } else {
            speaker="Twin";
            line="My sister and I split the shopping list. She gets the Potions. I get to count the change!";
        }
        break;
    case ROOM_KINNOW_SKATE:
        if(bg)line=id==1?
            "Four fresh decks hang in a row. The paint gleams under the shop lights.":
            "Give a wheel a flick. It spins and spins without a sound!";
        else if(id==2) {
            speaker="Skater";
            line="I like the teal board. On a sunny day it's the same color as the water by the pier.";
        } else {
            speaker="Youngster";
            line="I finally learned to stop! Now I can quit aiming for the flower beds.";
        }
        break;
    case ROOM_KINNOW_MAIL:
        if(bg) {
            switch(id) {
            case 1:line="Each island has its own little cubby. A letter for Valencia is ready to go.";break;
            case 2:line="There are samples of the Mail on the rack. Each sheet comes with a matching envelope.";break;
            case 3:line="The red postbox is freshly painted. There's a tiny wing on the brass mail slot.";break;
            default:line="The ink is still wet. Someone's drawn a little boat in the margin.";break;
            }
        } else if(id==2) {
            speaker="Gentleman";
            line="My grandson mails me a drawing from every island. I've nearly filled the fridge door.";
        } else {
            speaker="Picnicker";
            line="Dear Mom, Kinnow's so tall I have to tip my head back to see the sky...\n\nOh! Does that sound silly?";
        }
        break;
    default:return false;
    }
    caption(a,speaker,line,END_ISLE,false);
    return true;
}
